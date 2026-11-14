#pragma once

#include <atomic>

#include <miniaudio.h>

#include "AudioSource.hpp"
#include "Track.hpp"
#include "AudioTrack.hpp"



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


    /*
        AudioEngine(cfg):
        - Instantiate an AudioEngine
        - Initializes the engine and miniaudio with a config
    */
    AudioEngine(const AEConfig& cfg) {
        if (!init(cfg)) {
            std::cerr 
                << __func__ 
                << ": Could not initialize audio engine" 
                << 
            std::endl;
        }
    }


    /*
        ~AudioEngin():
        - Uninitializes miniaudio
        - Safely free's all tracks
    */
    ~AudioEngine() {
        ma_device_uninit(&m_device);
        for (auto* track : m_tracks) delete track;
        m_tracks.clear();
        delete m_masterTrack;
        m_masterTrack = nullptr;
    }


    /*
        init(cfg):
        - Initialize the engine and miniaudio with a config
    */
    bool init(const AEConfig& cfg) {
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

    void play() { m_playing = true;}
    void pause() { m_playing = false; }
    void stop() { m_playing = false; m_pendingSeek = true; }


    /*
        addTrack(type):
        - Add an AudioTrack or MIDITrack to the engine
    */
    Track* addTrack(const TrackType type) {
        if (type == TrackType::AUDIO) {
            AudioTrack* newTrack = new AudioTrack();
            newTrack->prepareBuffer(m_cfg.bufferSize);
            m_tracks.push_back(newTrack);
            return newTrack;
        }

        return nullptr;
    }


    /*
        setVirtualCursor(position):
        - Set the virtual cursor for the playhead to seek to
        - Playhead seeks to virtual cursor on stop()
    */
    void setVirtualCursor(const uint64_t position) 
    { m_virtualCursor = position; }

private:
    std::atomic<uint64_t>   m_playhead          = 0;
    std::atomic<uint64_t>   m_virtualCursor     = 0;
    std::atomic<bool>       m_pendingSeek       = false;
    std::atomic<bool>       m_playing           = false;

    std::vector<Track*>     m_tracks;
    AudioTrack*             m_masterTrack       = nullptr;

    ma_device               m_device;
    AEConfig                m_cfg;


    /*
        configureDevice():
        - Configure and start the miniaudio playback device
    */
    bool configureDevice() {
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
    static void dataCallback(ma_device* device, void* output, const void* input, ma_uint32 frameCount) {
        (void)input;
        auto* engine = static_cast<AudioEngine*>(device->pUserData);
        engine->process(static_cast<SampleFrame*>(output), frameCount);
    }


    /*
        process(output, bufferSize):
        - Render and mix a block of audio while managing the playhead
    */
    void process(SampleFrame* output, const uint32_t bufferSize) {
        if (m_pendingSeek.exchange(false)) {
            m_playhead = m_virtualCursor.load();
            m_pendingSeek = false;
        }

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
