#include "AudioEngine.hpp"

#include <filesystem>
#include <iostream>
#include <chrono>

namespace fs = std::filesystem;


// How long the audio thread should wait for the mutex, in microseconds
#define LOCK_WAIT 1000


/*
    AudioEngine(cfg):
    - Instantiate an AudioEngine
    - Initializes the engine and miniaudio with a config
*/
AudioEngine::AudioEngine(const AEConfig& cfg) {
    if (!init(cfg)) {
        std::cerr
            << __func__
            << ": Could not initialize audio engine"
            <<
        std::endl;
    }
}


/*
    ~AudioEngine():
    - Uninitializes the device first; this waits for a running callback to
      finish, so nothing is rendering while things are deleted
    - Then frees all tracks, the master track, clips and sources
*/
AudioEngine::~AudioEngine() {
    ma_device_uninit(&m_device);

    for (auto& [id, track] : m_tracks)
        delete track;

    delete m_masterTrack;

    for (auto& entry : m_clips)
        delete entry.clip;

    for (auto& [id, source] : m_audioSources)
        delete source;
}


/*
    init(cfg):
    - Stores the config and sets the sample rate sources decode to
    - Creates the master track, then configures and starts the device last
    - Returns false if the device couldn't be configured or started
*/
bool AudioEngine::init(const AEConfig& cfg) {
    m_cfg = cfg;
    AudioSource::setSampleRate(static_cast<uint32_t>(m_cfg.sampleRate));

    m_masterTrack = new AudioTrack();
    m_masterTrack->prepareBuffer(m_cfg.bufferSize);

    if (!configureDevice()) {
        std::cerr
            << __func__
            << ": Could not configure audio device"
            <<
        std::endl;
        return false;
    }

    return true;
}


/*
    addTrack(type):
    - Add a track and return its ID; only MediaType::AUDIO for now, MIDI
      returns an invalid ID
    - Reuses a free slot (bumping its generation) or appends a new one
    - Locks the mutex
*/
TrackID AudioEngine::addTrack(const MediaType type) {
    std::lock_guard<std::mutex> lock(m_mutex);

    if (type == MediaType::AUDIO) {
        if (!m_freeTrackIndices.empty()) {
            uint32_t index = m_freeTrackIndices.back();
            m_freeTrackIndices.pop_back();

            auto& pair = m_tracks[index];

            pair.first.generation++;
            pair.second = new AudioTrack();
            pair.second->prepareBuffer(m_cfg.bufferSize);
            return pair.first;
        }

        std::pair<TrackID, Track*> pair;
        pair.first = {static_cast<uint32_t>(m_tracks.size()), 0};
        pair.second = new AudioTrack();
        m_tracks.push_back(pair);
        pair.second->prepareBuffer(m_cfg.bufferSize);
        return pair.first;
    }

    return {};
}


/*
    removeTrack(id):
    - Remove a track and every clip on it
    - Stale IDs are ignored
    - Locks the mutex
*/
void AudioEngine::removeTrack(const TrackID id) {
    std::lock_guard<std::mutex> lock(m_mutex);

    Track* track = findTrack(id);
    if (!track) return;

    for (uint32_t index = 0; index < m_clips.size(); ++index) {
        const ClipEntry& entry = m_clips[index];

        if (
            entry.clip &&
            entry.track.index == id.index &&
            entry.track.generation == id.generation
        ) removeClipImpl(entry.id);
    }

    delete track;
    m_tracks[id.index].second = nullptr;
    m_freeTrackIndices.push_front(id.index);
}


/*
    addAudioClip(track, source, start, offset, end):
    - Create a clip on a track and overwrite any clips it overlaps
    - end = 0 plays to the end of the source
    - Returns an invalid ID if the track or source is stale, or the track
      isn't an audio track
    - Locks the mutex
*/
ClipID AudioEngine::addAudioClip(
    TrackID track,
    AudioSourceID source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) {
    std::lock_guard<std::mutex> lock(m_mutex);

    const ClipID id = createAudioClip(track, source, start, offset, end);

    if (id.index != UINT32_MAX)
        overwriteIfOverlap(id);

    return id;
}


/*
    createAudioClip(track, source, start, offset, end):
    - Body of addAudioClip without the lock or the overwrite
    - Validates the track and source, fills a clip slot (recording the track
      and source IDs in its ClipEntry), attaches the clip to the track and
      gives the clip its ID
    - Also used by overwriteIfOverlap to create the right piece of a split
*/
ClipID AudioEngine::createAudioClip(
    TrackID track,
    AudioSourceID source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) {
    Track* dst = findTrack(track);
    if (!dst || dst->getType() != MediaType::AUDIO)
        return {};

    if (source.index >= m_audioSources.size())
        return {};

    auto& [storedSourceID, audioSource] = m_audioSources[source.index];

    if (
        !audioSource ||
        storedSourceID.generation != source.generation ||
        !audioSource->isLoaded()
    ) return {};

    AudioClip* clip = new AudioClip(*audioSource, start, offset, end);
    ClipID id;

    if (!m_freeClipIndices.empty()) {
        const uint32_t index = m_freeClipIndices.back();
        m_freeClipIndices.pop_back();

        ClipEntry& entry = m_clips[index];

        ++entry.id.generation;
        entry.track = track;
        entry.source = source;
        entry.clip = clip;
        id = entry.id;
    }
    else {
        id = {static_cast<uint32_t>(m_clips.size()), 0};
        m_clips.push_back({id, track, source, clip});
    }

    if (!dst->addClip(clip)) {
        removeClipImpl(id);
        return {};
    }

    clip->setID(id);
    
    return id;
}


/*
    removeClip(id):
    - Detach a clip from its track and delete it; stale IDs are ignored
    - Locks the mutex
*/
void AudioEngine::removeClip(ClipID id) {
    std::lock_guard<std::mutex> lock(m_mutex);
    removeClipImpl(id);
}


/*
    removeClipImpl(id):
    - Body of removeClip without taking the lock
    - Internal callers (removeTrack, createAudioClip, overwriteIfOverlap)
      call this, since they already hold the lock
*/
void AudioEngine::removeClipImpl(ClipID id) {
    Clip* clip = findClip(id);
    if (!clip) return;

    ClipEntry& entry = m_clips[id.index];

    if (Track* track = findTrack(entry.track))
        track->removeClip(clip);

    delete clip;
    entry.clip = nullptr;
    entry.track = {};
    entry.source = {};

    m_freeClipIndices.push_front(id.index);
}


/*
    moveClip(id, amount):
    - Move a clip along its track by amount frames (negative moves left)
    - Overwrites any clips it lands on
    - Locks the mutex
*/
void AudioEngine::moveClip(ClipID id, int64_t amount) {
    std::lock_guard<std::mutex> lock(m_mutex);

    Clip* clip = findClip(id);
    if (clip == nullptr) return;

    Track* track = findTrack(m_clips[id.index].track);
    if (track == nullptr) return;

    if (track->moveClip(clip, amount))
        overwriteIfOverlap(id);
}


/*
    resizeClipStart(id, amount):
    - Move a clip's start by amount frames, keeping its end in place
    - Overwrites any clips it grows into
    - Locks the mutex
*/
void AudioEngine::resizeClipStart(ClipID id, int64_t amount) {
    std::lock_guard<std::mutex> lock(m_mutex);

    Clip* clip = findClip(id);
    if (clip == nullptr) return;

    Track* track = findTrack(m_clips[id.index].track);
    if (track == nullptr) return;

    if (track->resizeClipStart(clip, amount))
        overwriteIfOverlap(id);
}


/*
    resizeClipEnd(id, amount):
    - Move a clip's end by amount frames, keeping its start in place
    - Overwrites any clips it grows into
    - Locks the mutex
*/
void AudioEngine::resizeClipEnd(ClipID id, int64_t amount) {
    std::lock_guard<std::mutex> lock(m_mutex);

    Clip* clip = findClip(id);
    if (clip == nullptr) return;

    Track* track = findTrack(m_clips[id.index].track);
    if (track == nullptr) return;

    if (track->resizeClipEnd(clip, amount))
        overwriteIfOverlap(id);
}


/*
    moveClipToTrack(id, track):
    - Move a clip to another track of the same type, keeping its position
    - Updates the clip's stored TrackID and overwrites clips on the new track
    - Locks the mutex
*/
void AudioEngine::moveClipToTrack(ClipID id, TrackID track) {
    std::lock_guard<std::mutex> lock(m_mutex);

    Clip* clip = findClip(id);
    if (clip == nullptr) return;

    Track* oldTrack = findTrack(m_clips[id.index].track);
    if (oldTrack == nullptr) return;

    Track* newTrack = findTrack(track);
    if (newTrack == nullptr) return;
    if (newTrack->getType() != clip->getType()) return;

    oldTrack->removeClip(clip);

    if (newTrack->addClip(clip)) {
        m_clips[id.index].track = track;
        overwriteIfOverlap(id);
    }
}


/*
    loadAudioSource(path):
    - Decode a file into a new source and return its ID
    - Returns an invalid ID if the file doesn't exist or can't be decoded
    - No lock: the audio thread never reads the source table, and decoding
      is too slow to hold the lock for
*/
AudioSourceID AudioEngine::loadAudioSource(const std::string& path) {
    if (!fs::exists(path)) {
        std::cerr
            << __func__
            << ": Could not load audio source. Path does not exist: "
            << path
            <<
        std::endl;
        return {};
    }

    if (!m_freeAudioSourceIndices.empty()) {
        uint32_t index = m_freeAudioSourceIndices.back();
        m_freeAudioSourceIndices.pop_back();

        auto& pair = m_audioSources[index];

        pair.first.generation++;
        pair.second = new AudioSource(path);

        if (!pair.second->isLoaded()) {
            m_freeAudioSourceIndices.push_back(index);
            delete pair.second;
            pair.second = nullptr;
            return {};
        }

        return pair.first;
    }

    std::pair<AudioSourceID, AudioSource*> pair;
    pair.first = {static_cast<uint32_t>(m_audioSources.size()), 0};
    pair.second = new AudioSource(path);

    if (!pair.second->isLoaded()) {
        delete pair.second;
        pair.second = nullptr;
        return {};
    }

    m_audioSources.push_back(pair);
    return pair.first;
}


/*
    unloadAudioSource(id):
    - Delete a source and free its slot
    - Does nothing if any clip still uses it (or the ID is stale)
    - No lock: a source no clip uses can't be read by the audio thread
*/
void AudioEngine::unloadAudioSource(const AudioSourceID id) {
    if (
        id.index < m_audioSources.size()  &&
        m_audioSources[id.index].second   &&
        m_audioSources[id.index].first.generation == id.generation
    ) {
        for (const ClipEntry& entry : m_clips) {
            if (
                entry.clip &&
                entry.source.index == id.index &&
                entry.source.generation == id.generation
            ) return;
        }
        
        delete m_audioSources[id.index].second;
        m_audioSources[id.index].second = nullptr;
        m_freeAudioSourceIndices.push_front(id.index);
    }
}


/*
    setTrackGain(id, gain) / setTrackPan(id, pan) /
    setTrackMute(id, mute) / setTrackSolo(id, solo):
    - Set a track parameter; values are atomic, so no lock
    - Returns false if the TrackID is stale
*/
bool AudioEngine::setTrackGain(TrackID id, float gain) {
    Track* track = findTrack(id);
    if (track == nullptr) return false;
    track->setGain(gain);
    return true;
}

bool AudioEngine::setTrackPan(TrackID id, float pan) {
    Track* track = findTrack(id);
    if (track == nullptr) return false;
    track->setPan(pan);
    return true;
}

bool AudioEngine::setTrackMute(TrackID id, bool mute) {
    Track* track = findTrack(id);
    if (track == nullptr) return false;
    track->setMute(mute);
    return true;
}

bool AudioEngine::setTrackSolo(TrackID id, bool solo) {
    Track* track = findTrack(id);
    if (track == nullptr) return false;
    track->setSolo(solo);
    return true;
}


/*
    setTrackName(id, name):
    - Rename a track; the audio thread never reads names, so no lock
    - Returns false if the TrackID is stale
*/
bool AudioEngine::setTrackName(TrackID id, const std::string& name) {
    if (name.empty()) return false;
    Track* track = findTrack(id);
    if (track == nullptr) return false;
    track->setName(name);
    return true;
}


/*
    getTrackGain(id) / getTrackPan(id) /
    isTrackMuted(id) / isTrackSoloed(id) / getTrackName(id):
    - Read a track parameter
    - Stale TrackID returns INVALID_GAIN / INVALID_PAN, false, or ""
*/
float AudioEngine::getTrackGain(TrackID id) const {
    const Track* track = findTrack(id);
    if (track == nullptr) return INVALID_GAIN;
    return track->getGain();
}

float AudioEngine::getTrackPan(TrackID id) const {
    const Track* track = findTrack(id);
    if (track == nullptr) return INVALID_PAN;
    return track->getPan();
}

bool AudioEngine::isTrackMuted(TrackID id) const {
    const Track* track = findTrack(id);
    if (track == nullptr) return false;
    return track->isMuted();
}

bool AudioEngine::isTrackSoloed(TrackID id) const {
    const Track* track = findTrack(id);
    if (track == nullptr) return false;
    return track->isSoloed();
}

std::string AudioEngine::getTrackName(TrackID id) const {
    const Track* track = findTrack(id);
    if (track == nullptr) return "";
    return track->getName();
}


/*
    setClipGain(id, gain) / setClipPan(id, pan):
    - Set a clip parameter; values are atomic, so no lock
    - Returns false if the ClipID is stale
*/
bool AudioEngine::setClipGain(ClipID id, float gain) {
    Clip* clip = findClip(id);
    if (clip == nullptr) return false;
    clip->setGain(gain);
    return true;
}

bool AudioEngine::setClipPan(ClipID id, float pan) {
    Clip* clip = findClip(id);
    if (clip == nullptr) return false;
    clip->setPan(pan);
    return true;
}


/*
    getClipGain(id) / getClipPan(id):
    - Read a clip parameter
    - Stale ClipID returns INVALID_GAIN / INVALID_PAN
*/
float AudioEngine::getClipGain(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return INVALID_GAIN;
    return clip->getGain();
}

float AudioEngine::getClipPan(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return INVALID_PAN;
    return clip->getPan();
}


/*
    getClipStart(id) / getClipEnd(id) / getClipOffset(id):
    - Read a clip's timeline position or source offset
    - Main thread is the only writer, so no lock
    - Stale ClipID returns INVALID_POSITION
*/
uint64_t AudioEngine::getClipStart(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return INVALID_POSITION;
    return clip->getStart();
}

uint64_t AudioEngine::getClipEnd(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return INVALID_POSITION;
    return clip->getEnd();
}

uint64_t AudioEngine::getClipOffset(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return INVALID_POSITION;
    return clip->getOffset();
}


/*
    getClipTrack(id):
    - Get the TrackID a clip lives on (stored in m_clips)
    - Stale ClipID returns an invalid TrackID ({})
*/
TrackID AudioEngine::getClipTrack(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return {};

    TrackID trackID = m_clips[id.index].track;
    if (findTrack(trackID) == nullptr) return {};
    return trackID; 
}


/*
    getClipSource(id):
    - Get the AudioSourceID an audio clip plays from (stored in m_clips)
    - Returns an invalid AudioSourceID ({}) if the ClipID is stale or not
      an audio clip
*/
AudioSourceID AudioEngine::getClipSource(ClipID id) const {
    const Clip* clip = findClip(id);
    if (clip == nullptr) return {};
    return m_clips[id.index].source;
}


/*
    getClipAt(track, position):
    - Get the clip on a track that covers position
    - Returns an invalid ClipID ({}) if there is none or the TrackID is stale
*/
ClipID AudioEngine::getClipAt(TrackID trackID, uint64_t position) const {
    const Track* track = findTrack(trackID);
    if (track == nullptr) return {};
    const Clip* clip = track->getClipAt(position);
    if (clip == nullptr) return {};
    return clip->getID();
}


/*
    getClipsInRange(track, start, end):
    - Get every clip on a track that overlaps [start, end)
    - Returns an empty vector if the TrackID is stale
*/
std::vector<ClipID> AudioEngine::getClipsInRange(TrackID trackID, uint64_t start, uint64_t end) const {
    const Track* track = findTrack(trackID);
    if (track == nullptr) return {};

    auto clips = track->getClipsInRange(start, end);
    std::vector<ClipID> clipIDs = {};

    for (auto* clip : clips) 
        clipIDs.push_back(clip->getID());

    return clipIDs;
}


/*
    getTracks():
    - Get the IDs of every live track, in slot order
*/
std::vector<TrackID> AudioEngine::getTracks() const {
    std::vector<TrackID> tracks = {};

    for (auto& [id, ptr] : m_tracks) {
        if (ptr != nullptr) tracks.push_back(id);
    }

    return tracks;
}


/*
    setVirtualCursor(position):
    - Set the cursor for the playhead to seek to
    - Playhead seeks to cursor on stop()
*/
void AudioEngine::setVirtualCursor(const uint64_t position) { m_virtualCursor = position; }


/*
    configureDevice():
    - Configure and start the miniaudio playback device
*/
bool AudioEngine::configureDevice() {
    ma_device_config config     = ma_device_config_init(ma_device_type_playback);
    config.playback.format      = ma_format_f32;
    config.playback.channels    = 2;
    config.sampleRate           = static_cast<uint32_t>(m_cfg.sampleRate);
    config.periodSizeInFrames   = static_cast<uint32_t>(m_cfg.bufferSize);
    config.dataCallback         = dataCallback;
    config.pUserData            = this;

    if (ma_device_init(nullptr, &config, &m_device) != MA_SUCCESS) return false;
    if (ma_device_start(&m_device) != MA_SUCCESS) return false;
    return true;
}


/*
    dataCallback(device, output, input, frameCount):
    - Forward miniaudio's audio requests to the engine
*/
void AudioEngine::dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
    (void)input;
    auto* engine = static_cast<AudioEngine*>(device->pUserData);
    engine->process(static_cast<SampleFrame*>(output), frameCount);
}


/*
    process(output, bufferSize):
    - Runs on the audio thread for every block
    - Applies a pending seek, renders each track into its buffer, mixes the
      buffers into the output and advances the playhead
    - output is miniaudio's buffer, already zeroed, so a block that returns
      early plays silence
*/
void AudioEngine::process(SampleFrame* output, const uint32_t bufferSize) {
    // Edits hold the mutex for microseconds, so spin on try_lock for a short,
    // bounded time instead of skipping the block straight away. Never sleep
    // or block here. If the deadline passes, skip this block (silence).
    std::unique_lock<std::mutex> lock(m_mutex, std::defer_lock);
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::microseconds(500);
    while (!lock.try_lock())
        if (std::chrono::steady_clock::now() > deadline) return;

    if (m_pendingSeek.exchange(false))
        m_playhead = m_virtualCursor.load();

    if (!m_playing) return;

    uint64_t playhead = m_playhead;
    SampleBuffer buffer = { output, bufferSize, playhead };

    for (auto& [id, track] : m_tracks) {
        if (!track) continue;
        track->render(playhead, bufferSize);
        track->mixInto(buffer);
    }

    m_masterTrack->mixInto(buffer);
    m_playhead = playhead + bufferSize;
}


/*
    findClip(id) / findTrack(id):
    - Look up an object by ID
    - Returns nullptr if the index is out of range, the generation doesn't
      match (stale ID), or the slot is free
*/
Clip* AudioEngine::findClip(ClipID id) {
    if (id.index >= m_clips.size())
        return nullptr;

    const ClipEntry& entry = m_clips[id.index];

    if (entry.id.generation != id.generation)
        return nullptr;

    return entry.clip;
}


const Clip* AudioEngine::findClip(ClipID id) const {
    if (id.index >= m_clips.size())
        return nullptr;

    const ClipEntry& entry = m_clips[id.index];

    if (entry.id.generation != id.generation)
        return nullptr;

    return entry.clip;
}


Track* AudioEngine::findTrack(TrackID id) {
    if (id.index >= m_tracks.size())
        return nullptr;

    auto& [storedID, track] = m_tracks[id.index];

    if (storedID.generation != id.generation)
        return nullptr;

    return track;
}


const Track* AudioEngine::findTrack(TrackID id) const {
    if (id.index >= m_tracks.size())
        return nullptr;

    auto& [storedID, track] = m_tracks[id.index];

    if (storedID.generation != id.generation)
        return nullptr;

    return track;
}


/*
    overwriteIfOverlap(id):
    - Resolve every clip on the same track that overlaps this one, so clips
      never overlap. For each other clip:
        - inside this clip              -> removed
        - covers only this clip's start -> its end is trimmed back
        - covers only this clip's end   -> its start is trimmed forward
          (offset moves with it)
        - covers this whole clip        -> split: it keeps the left piece
          and a new clip is created for the right piece
    - Called after every add, move, resize and move to another track
    - Caller must hold the lock
*/
void AudioEngine::overwriteIfOverlap(ClipID id) {
    Clip* clip = findClip(id);
    if (!clip) return;

    const TrackID trackID = m_clips[id.index].track;

    std::vector<ClipID> overlapping;

    for (const ClipEntry& other : m_clips) {
        if (!other.clip || other.clip == clip)
            continue;

        if (
            other.track.index != trackID.index ||
            other.track.generation != trackID.generation
        ) continue;

        if (
            other.clip->getStart() < clip->getEnd() &&
            other.clip->getEnd() > clip->getStart()
        ) overlapping.push_back(other.id);
    }

    Track* track = findTrack(trackID);
    if (!track) return;

    for (ClipID otherID : overlapping) {
        Clip* otherClip = findClip(otherID);
        if (!otherClip) continue;

        // Inside: remove it
        if (
            otherClip->getStart() >= clip->getStart() &&
            otherClip->getEnd() <= clip->getEnd()
        ) {
            removeClipImpl(otherID);
            continue;
        }

        // Covers our start: trim its tail
        if (
            otherClip->getStart() < clip->getStart() &&
            otherClip->getEnd() <= clip->getEnd()
        ) {
            const uint64_t trimAmount =
                otherClip->getEnd() - clip->getStart();

            track->resizeClipEnd(
                otherClip,
                -static_cast<int64_t>(trimAmount)
            );
            continue;
        }

        // Covers our end: trim its head
        if (
            otherClip->getStart() >= clip->getStart() &&
            otherClip->getEnd() > clip->getEnd()
        ) {
            const uint64_t trimAmount =
                clip->getEnd() - otherClip->getStart();

            track->resizeClipStart(
                otherClip,
                static_cast<int64_t>(trimAmount)
            );
            continue;
        }

        // Covers us entirely: split it. Copy it as the right piece, trim the
        // copy's head to our end, then trim the original's tail to our start.
        const AudioSourceID sourceID = m_clips[otherID.index].source;

        if (sourceID.index == UINT32_MAX)
            continue;

        const uint64_t originalEnd = otherClip->getEnd();

        const ClipID rightID = createAudioClip(
            trackID,
            sourceID,
            otherClip->getStart(),
            otherClip->getOffset(),
            originalEnd
        );

        Clip* rightClip = findClip(rightID);
        if (!rightClip) continue;

        rightClip->setGain(otherClip->getGain());
        rightClip->setPan(otherClip->getPan());

        track->resizeClipStart(
            rightClip,
            static_cast<int64_t>(clip->getEnd() - otherClip->getStart())
        );

        track->resizeClipEnd(
            otherClip,
            -static_cast<int64_t>(originalEnd - clip->getStart())
        );
    }
}
