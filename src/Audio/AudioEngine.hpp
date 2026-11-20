#pragma once

#include <atomic>
#include <deque>
#include <utility>
#include <string>
#include <mutex>
#include <vector>

#include <miniaudio.h>

#include "AudioSource.hpp"
#include "Track.hpp"
#include "AudioTrack.hpp"

#define INVALID_ID UINT32_MAX;

/*
    Invalid getter values:
    - Returned by engine getters when the ID is stale
    - Each is outside the range the setters allow
*/
inline constexpr float      INVALID_GAIN        = -1.f;         // gain is [0, 2]
inline constexpr float      INVALID_PAN         = -2.f;         // pan is [-1, 1]
inline constexpr uint64_t   INVALID_POSITION    = UINT64_MAX;   // start, end, offset

class AudioEngine;

/*
    ClipEntry:
    - One slot in the engine's clip table
    - track and source are the IDs the clip currently belongs to
    - source is {} for non-audio clips; clip is nullptr while the slot is free
*/
struct ClipEntry {
    ClipID          id;
    TrackID         track;
    AudioSourceID   source;
    Clip*           clip = nullptr;
};

/*
    SampleRate:
    - A wrapper enum for some of miniaudio's "ma_standard_sample_rate" values
    - Currently has SR44100, SR48000, SR96000
*/
enum class SampleRate : uint32_t {
    SR44100 = ma_standard_sample_rate_44100,
    SR48000 = ma_standard_sample_rate_48000,
    SR96000 = ma_standard_sample_rate_96000,
};

/*
    AEConfig:
    - sampleRate = device rate; every AudioSource is decoded to it
    - bufferSize = frames per audio callback; also the size of every
      track's render buffer
*/
struct AEConfig {
    SampleRate sampleRate = SampleRate::SR48000;
    uint64_t bufferSize = 512;
};


/*
    AudioEngine:
    - Owns every track, clip and audio source; callers only ever hold IDs
    - The public interface for all edits, including overwriting overlapping
      clips
    - Runs the miniaudio playback device and renders audio on its callback
    - Threading: public methods are called from one main thread. Parameters
      (gain, pan, mute, solo) are atomic; structural edits lock m_mutex,
      which the audio thread only waits on briefly (see process())
*/
class AudioEngine {
public:
    AudioEngine() = delete;
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine(const AudioEngine&&) = delete;
    AudioEngine operator=(const AudioEngine&) = delete;

    AudioEngine(const AEConfig& cfg);
    ~AudioEngine();

    bool init(const AEConfig& cfg);

    void play() { m_playing = true;}
    void pause() { m_playing = false; }
    void stop() { m_playing = false; m_pendingSeek = true; }

    void setVirtualCursor(const uint64_t position);

    AudioSourceID loadAudioSource(const std::string& path);
    void unloadAudioSource(const AudioSourceID id);

    // Track lifetime
    TrackID addTrack(const MediaType type);
    void removeTrack(const TrackID id);
    
    // Clip lifetime
    ClipID addAudioClip(
        TrackID track,
        AudioSourceID source,
        uint64_t start  = 0,
        uint64_t offset = 0,
        uint64_t end    = 0
    );

    void removeClip(ClipID id);

    // Clip edits (all overwrite overlapping clips)
    void moveClip(ClipID id, int64_t amount);
    void resizeClipStart(ClipID id, int64_t amount);
    void resizeClipEnd(ClipID id, int64_t amount);
    void moveClipToTrack(ClipID id, TrackID track);

    // Track parameters
    bool setTrackGain(TrackID id, float gain);
    bool setTrackPan(TrackID id, float pan);
    bool setTrackMute(TrackID id, bool mute);
    bool setTrackSolo(TrackID id, bool solo);
    bool setTrackName(TrackID id, const std::string& name);

    float        getTrackGain(TrackID id) const;
    float        getTrackPan(TrackID id) const;
    bool         isTrackMuted(TrackID id) const;
    bool         isTrackSoloed(TrackID id) const;
    std::string  getTrackName(TrackID id) const;

    // Clip parameters
    bool setClipGain(ClipID id, float gain);
    bool setClipPan(ClipID id, float pan);

    float        getClipGain(ClipID id) const;
    float        getClipPan(ClipID id) const;

    // Queries
    uint64_t     getClipStart(ClipID id) const;
    uint64_t     getClipEnd(ClipID id) const;
    uint64_t     getClipOffset(ClipID id) const;
    TrackID      getClipTrack(ClipID id) const;
    AudioSourceID getClipSource(ClipID id) const;

    ClipID                      getClipAt(TrackID track, uint64_t position) const;
    std::vector<ClipID>         getClipsInRange(TrackID track, uint64_t start, uint64_t end) const;
    std::vector<TrackID>        getTracks() const;


private:
    // Playback state, shared with the audio thread
    std::atomic<uint64_t>   m_playhead          = 0;
    std::atomic<uint64_t>   m_virtualCursor     = 0;
    std::atomic<bool>       m_pendingSeek       = false;
    std::atomic<bool>       m_playing           = false;

    // Slot tables: a free slot has a null pointer and its index is in the
    // free deque (pushed to the front, taken from the back: oldest reused first)
    std::vector<std::pair<TrackID, Track*>>     m_tracks;
    std::deque<uint32_t>    m_freeTrackIndices;

    std::vector<std::pair<AudioSourceID, AudioSource*>> m_audioSources;
    std::deque<uint32_t>    m_freeAudioSourceIndices;

    std::vector<ClipEntry>  m_clips;
    std::deque<uint32_t>    m_freeClipIndices;

    AudioTrack*             m_masterTrack       = nullptr;    // not routed yet

    ma_device               m_device;
    AEConfig                m_cfg;

    bool                    m_deviceInitialized = false;

    std::mutex              m_mutex;        // held by structural edits and by process()

    bool configureDevice();
    static void dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount);
    void process(SampleFrame* output, const uint32_t bufferSize);

    Clip* findClip(ClipID id);
    const Clip* findClip(ClipID id) const;

    Track* findTrack(TrackID id);
    const Track* findTrack(TrackID id) const;

    void overwriteIfOverlap(ClipID id);

    void removeClipImpl(ClipID id);

    ClipID createAudioClip(
        TrackID track,
        AudioSourceID source,
        uint64_t start  = 0,
        uint64_t offset = 0,
        uint64_t end    = 0
    );
};
