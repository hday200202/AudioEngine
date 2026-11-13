#pragma once

#include <atomic>

#include <miniaudio.h>

#include "AudioSource.hpp"
#include "Track.hpp"
#include "AudioTrack.hpp"

enum class SampleRate : uint32_t {
    SR44100 = ma_standard_sample_rate_44100,
    SR48000 = ma_standard_sample_rate_48000,
    SR96000 = ma_standard_sample_rate_96000,
};

struct AEConfig {
    SampleRate sampleRate = SampleRate::SR48000;
    uint64_t bufferSize = 512;
};

class AudioEngine {
public:
    AudioEngine() = delete;
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine(const AudioEngine&&) = delete;
    AudioEngine operator=(const AudioEngine&) = delete;

    AudioEngine(const AEConfig& cfg) {
        m_cfg = cfg;
        AudioSource::setSampleRate(static_cast<uint32_t>(m_cfg.sampleRate));
        configureDevice();
        m_masterTrack = new AudioTrack();
        m_masterTrack->prepareBuffer(m_cfg.bufferSize);
    }

    ~AudioEngine() {
        ma_device_uninit(&m_device);
        for (auto* track : m_tracks) delete track;
        m_tracks.clear();
        delete m_masterTrack;
        m_masterTrack = nullptr;
    }

    void play() { m_playing = true;}
    void pause() { m_playing = false; }
    void stop() { m_playing = false; m_playhead = m_virtualCursor; }

    Track* addTrack(const TrackType type) {
        if (type == TrackType::AUDIO) {
            AudioTrack* newTrack = new AudioTrack();
            newTrack->prepareBuffer(m_cfg.bufferSize);
            m_tracks.push_back(newTrack);
            return newTrack;
        }

        return nullptr;
    }

    

private:
    std::atomic<uint64_t> m_playhead = 0;
    uint64_t m_virtualCursor = 0;
    std::vector<Track*> m_tracks;
    AudioTrack* m_masterTrack = nullptr;

    ma_device m_device;

    std::atomic<bool> m_playing = false;

    AEConfig m_cfg;

    bool configureDevice() {
        ma_device_config config     = ma_device_config_init(ma_device_type_playback);
        config.playback.format      = ma_format_f32;
        config.playback.channels    = 2;
        config.sampleRate           = static_cast<uint32_t>(m_cfg.sampleRate);
        config.periodSizeInFrames   = static_cast<uint32_t>(m_cfg.bufferSize);
        config.dataCallback         = dataCallback;
        config.pUserData            = this;

        if (ma_device_init(nullptr, &config, &m_device) != MA_SUCCESS) return false;
        ma_device_start(&m_device);
        return true;
    }

    static void dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
        (void)input;
        auto* engine = static_cast<AudioEngine*>(device->pUserData);
        engine->process(static_cast<SampleFrame*>(output), frameCount);
    }

    void process(SampleFrame* output, const uint32_t bufferSize) {
        if (!m_playing) return;

        uint64_t playhead = m_playhead;
        SampleBuffer buffer = { output, bufferSize, playhead };

        for (auto* track : m_tracks) {
            track->render(playhead, bufferSize);
            track->mixInto(buffer);
        }

        m_masterTrack->mixInto(buffer);
        m_playhead = playhead + bufferSize;
    }
};