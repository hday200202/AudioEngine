#pragma once

#include <atomic>
#include <deque>
#include <utility>
#include <string>
#include <variant>
#include <tuple>

#include <miniaudio.h>

#include "AudioSource.hpp"
#include "Track.hpp"
#include "AudioTrack.hpp"
#include "Edits.hpp"

#define INVALID_ID UINT32_MAX;
#define MAX_EDITS 1024

class AudioEngine;

/*
    SampleRate:
    - A wrapper enum for some ofminiaudio's "ma_standard_sample_rate" values
    - Currently has SR44100, SR48000, SR96000
*/
enum class SampleRate : uint32_t {
    SR44100 = ma_standard_sample_rate_44100,
    SR48000 = ma_standard_sample_rate_48000,
    SR96000 = ma_standard_sample_rate_96000,
};

/*
    AEConfig:
    - A struct containing sampleRate and bufferSize for configuring the 
      ma_device
*/
struct AEConfig {
    SampleRate sampleRate = SampleRate::SR48000;
    uint64_t bufferSize = 512;
};


/*
    AudioEngine:
    - Coordinator of miniaudio
    - Owns a list of Tracks (Audio or MIDI) and acts as the public interface
      into those tracks.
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
    TrackID addTrack(const TrackType type);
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


private:
    std::atomic<uint64_t>   m_playhead          = 0;
    std::atomic<uint64_t>   m_virtualCursor     = 0;
    std::atomic<bool>       m_pendingSeek       = false;
    std::atomic<bool>       m_playing           = false;

    std::vector<std::pair<TrackID, Track*>>     m_tracks;
    std::deque<uint32_t>    m_freeTrackIndices;

    std::vector<std::pair<AudioSourceID, AudioSource*>> m_audioSources;
    std::deque<uint32_t>    m_freeAudioSourceIndices;

    std::vector<std::tuple<ClipID, TrackID, Clip*>>     m_clips;
    std::deque<uint32_t>    m_freeClipIndices;

    Edit                    m_editQueue[MAX_EDITS];
    std::atomic<uint32_t>   m_editRead          = 0;
    std::atomic<uint32_t>   m_editWrite         = 0;

    AudioTrack*             m_masterTrack       = nullptr;

    ma_device               m_device;
    AEConfig                m_cfg;

    bool                    m_deviceInitialized = false;

    bool configureDevice();
    static void dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount);
    void process(SampleFrame* output, const uint32_t bufferSize);

    bool submitEdit(const Edit& edit);
    void applyEdits();

    Clip* findClip(ClipID id);
    const Clip* findClip(ClipID id) const;

    Track* findTrack(TrackID id);
    const Track* findTrack(TrackID id) const;

    void overwriteIfOverlap(ClipID id);

    ClipID createAudioClip(
        TrackID track,
        AudioSourceID source,
        uint64_t start  = 0,
        uint64_t offset = 0,
        uint64_t end    = 0
    );

    friend class TrackHandle;
    friend class ClipHandle;
};
