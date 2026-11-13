#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <iostream>

#include <miniaudio.h>

#include "Samples.hpp"


/*
    AudioSource:
    - A window into audio data in memory
*/
class AudioSource {
public:
    AudioSource() = delete;
    AudioSource(const AudioSource&) = delete;
    AudioSource(const AudioSource&&) = delete;


    /*
        AudioSource(filePath, channels, sampleRate):
        - instantiate an AudioSource with decoded audio data from a file
        - optional sampleRate param, leave it to use the audio file's config
    */
    AudioSource(const std::string& filePath) {
        ma_decoder_config cfg;
        cfg = ma_decoder_config_init(
            ma_format_f32, 
            m_channels, 
            m_sampleRate
        );

        uint64_t size = 0; void* pcm = nullptr;
        ma_result result = ma_decode_file(
            filePath.c_str(), 
            &cfg, 
            &size, 
            &pcm
        );

        if (result == MA_SUCCESS) {
            const float* samples = (const float*)pcm;
            m_data.resize(size);

            for (size_t i = 0; i < m_data.size(); ++i) {
                m_data[i] = {
                    samples[i * m_channels], 
                    samples[i * m_channels + 1]
                };
            }

            m_loaded = true;
        }
        else {
            std::cerr 
                << __func__ 
                << ": Could not decode file: " 
                << filePath 
                << 
            std::endl;            
        }

        ma_free(pcm, &cfg.allocationCallbacks);
    }


    /*
        getData():
        - retreive sample data starting at offset
    */
    SampleFrame* getData(const uint64_t offset = 0) {
        if (offset < getSize())
            return &m_data[offset];
        return nullptr;
    }


    /*
        getData(): const overload
        - retreive sample data starting at offset
    */
    const SampleFrame* getData(const uint64_t offset = 0) const {
        if (offset < getSize())
            return &m_data[offset];
        return nullptr;
    }


    /*
        setData():
        - load audio data from memory
        - size = total number of SampleFrames
    */
    void setData(
        const SampleFrame* data, 
        const uint64_t size
    ) { m_data.assign(data, data + size); m_loaded = true; }


    /*
        getSize():
        - returns the total number of sample frames
    */
    uint64_t getSize() const { return m_data.size(); }


    uint32_t getChannels() const { return m_channels; }
    static uint32_t getSampleRate() { return m_sampleRate; }

    bool isLoaded() const { return m_loaded; }

private:
    static inline uint32_t m_sampleRate = 48000;
    static constexpr uint32_t m_channels = 2;
    std::vector<SampleFrame> m_data;

    bool m_loaded = false;

    static void setSampleRate(const uint32_t sampleRate) { m_sampleRate = sampleRate; }

    friend class AudioEngine;
};