#include "AudioEngine.hpp"

#include <filesystem>
#include <iostream>

namespace fs = std::filesystem;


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
    - Uninitializes miniaudio
    - Free all owned tracks
*/
AudioEngine::~AudioEngine() {
    ma_device_uninit(&m_device);

    for (auto& [id, track] : m_tracks)
        delete track;

    delete m_masterTrack;

    for (auto& [id, trackID, clip] : m_clips)
        delete clip;

    for (auto& [id, source] : m_audioSources)
        delete source;
}


/*
    init(cfg):
    - Initialize the engine and miniaudio with a config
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
    - Add an AudioTrack or MIDITrack to the engine
*/
TrackID AudioEngine::addTrack(const TrackType type) {
    if (type == TrackType::AUDIO) {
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


void AudioEngine::removeTrack(const TrackID id) {
    Track* track = findTrack(id);
    if (!track) return;

    for (uint32_t index = 0; index < m_clips.size(); ++index) {
        const auto& [clipID, trackID, clip] = m_clips[index];

        if (
            clip &&
            trackID.index == id.index &&
            trackID.generation == id.generation
        ) removeClip(clipID);
    }

    delete track;
    m_tracks[id.index].second = nullptr;
    m_freeTrackIndices.push_front(id.index);
}


ClipID AudioEngine::addAudioClip(
    TrackID track,
    AudioSourceID source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) {
    const ClipID id = createAudioClip(track, source, start, offset, end);

    if (id.index != UINT32_MAX)
        overwriteIfOverlap(id);

    return id;
}


ClipID AudioEngine::createAudioClip(
    TrackID track,
    AudioSourceID source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) {
    Track* dst = findTrack(track);
    if (!dst || dst->getType() != TrackType::AUDIO)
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

        auto& [storedID, trackID, storedClip] = m_clips[index];

        ++storedID.generation;
        trackID = track;
        storedClip = clip;
        id = storedID;
    }
    else {
        id = {static_cast<uint32_t>(m_clips.size()), 0};
        m_clips.emplace_back(id, track, clip);
    }

    if (!dst->addClip(clip)) {
        removeClip(id);
        return {};
    }
    
    return id;
}


void AudioEngine::removeClip(ClipID id) {
    Clip* clip = findClip(id);
    if (!clip) return;

    auto& [storedID, trackID, storedClip] = m_clips[id.index];

    if (Track* track = findTrack(trackID))
        track->removeClip(clip);

    delete clip;
    storedClip = nullptr;
    trackID = {};

    m_freeClipIndices.push_front(id.index);
}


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


void AudioEngine::unloadAudioSource(const AudioSourceID id) {
    if (
        id.index < m_audioSources.size()  &&
        m_audioSources[id.index].second   &&
        m_audioSources[id.index].first.generation == id.generation
    ) {
        AudioSource* source = m_audioSources[id.index].second;

        for (const auto& [clipID, trackID, clip] : m_clips) {
            if (!clip || clip->getType() != ClipType::AUDIO)
                continue;

            auto* audioClip = static_cast<AudioClip*>(clip);

            if (&audioClip->getSource() == source)
                return;
        }
        
        delete m_audioSources[id.index].second;
        m_audioSources[id.index].second = nullptr;
        m_freeAudioSourceIndices.push_front(id.index);
    }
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
    - Render and mix a block of audio while managing the playhead
*/
void AudioEngine::process(SampleFrame* output, const uint32_t bufferSize) {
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


bool AudioEngine::submitEdit(const Edit& edit) {
    const uint32_t write = m_editWrite.load(std::memory_order_relaxed);
    const uint32_t next = (write + 1) % MAX_EDITS;

    if (next == m_editRead.load(std::memory_order_acquire))
        return false;

    m_editQueue[write] = edit;
    m_editWrite.store(next, std::memory_order_release);

    return true;
}


void AudioEngine::applyEdits() {
    uint32_t read = m_editRead.load(std::memory_order_relaxed);
    const uint32_t write = m_editWrite.load(std::memory_order_acquire);

    while (read != write) {
        const Edit& edit = m_editQueue[read];

        std::visit([this](const auto& command) {
            using Command = std::decay_t<decltype(command)>;

            if constexpr (
                std::is_same_v<Command, SetTrackGain>   ||
                std::is_same_v<Command, SetTrackPan>    ||
                std::is_same_v<Command, SetTrackMute>   ||
                std::is_same_v<Command, SetTrackSolo>   ||
                std::is_same_v<Command, SetTrackName>
            ) {
                Track* track = findTrack(command.track);
                if (!track) return;

                if constexpr (std::is_same_v<Command, SetTrackGain>)
                    track->setGain(command.gain);
                else if constexpr (std::is_same_v<Command, SetTrackPan>)
                    track->setPan(command.pan);
                else if constexpr (std::is_same_v<Command, SetTrackMute>)
                    track->setMute(command.mute);
                else if constexpr (std::is_same_v<Command, SetTrackSolo>)
                    track->setSolo(command.solo);
                else if constexpr (std::is_same_v<Command, SetTrackName>)
                    track->setName(command.name);
            }
            else if constexpr (
                std::is_same_v<Command, SetClipGain> ||
                std::is_same_v<Command, SetClipPan>
            ) {
                Clip* clip = findClip(command.clip);
                if (!clip) return;

                if constexpr (std::is_same_v<Command, SetClipGain>)
                    clip->setGain(command.gain);
                else
                    clip->setPan(command.pan);
            }
        }, edit);

        read = (read + 1) % MAX_EDITS;
        m_editRead.store(read, std::memory_order_release);
    }
}


Clip* AudioEngine::findClip(ClipID id) {
    if (id.index >= m_clips.size())
        return nullptr;

    auto& [storedID, trackID, clip] = m_clips[id.index];

    if (storedID.generation != id.generation)
        return nullptr;

    return clip;
}


const Clip* AudioEngine::findClip(ClipID id) const {
    if (id.index >= m_clips.size())
        return nullptr;

    auto& [storedID, trackID, clip] = m_clips[id.index];

    if (storedID.generation != id.generation)
        return nullptr;

    return clip;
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


void AudioEngine::overwriteIfOverlap(ClipID id) {
    Clip* clip = findClip(id);
    if (!clip) return;

    const TrackID trackID = std::get<1>(m_clips[id.index]);

    std::vector<ClipID> overlapping;

    for (const auto& [otherID, otherTrackID, otherClip] : m_clips) {
        if (!otherClip || otherClip == clip)
            continue;

        if (
            otherTrackID.index != trackID.index ||
            otherTrackID.generation != trackID.generation
        ) continue;

        if (
            otherClip->getStart() < clip->getEnd() &&
            otherClip->getEnd() > clip->getStart()
        ) overlapping.push_back(otherID);
    }

    Track* track = findTrack(trackID);
    if (!track) return;

    for (ClipID otherID : overlapping) {
        Clip* otherClip = findClip(otherID);
        if (!otherClip) continue;

        if (
            otherClip->getStart() >= clip->getStart() &&
            otherClip->getEnd() <= clip->getEnd()
        ) {
            removeClip(otherID);
            continue;
        }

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

        auto* audioClip = static_cast<AudioClip*>(otherClip);

        AudioSourceID sourceID;
        for (const auto& [candidateID, source] : m_audioSources) {
            if (source == &audioClip->getSource()) {
                sourceID = candidateID;
                break;
            }
        }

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
