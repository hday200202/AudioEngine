#pragma once

#include <cstdint>
#include <string>
#include <vector>


#include "Samples.hpp"

struct AudioSourceID {
    uint32_t index = UINT32_MAX;
    uint32_t generation = 0;
};

/*
    AudioSource:
    - Decoded audio held in memory as stereo frames at the engine's sample
      rate; clips point into it
    - Loaded, owned and deleted by the engine
*/
class AudioSource {
public:
    AudioSource() = delete;
    AudioSource(const AudioSource&) = delete;
    AudioSource(const AudioSource&&) = delete;

    AudioSource(const std::string& filePath);

    SampleFrame* getData(const uint64_t offset = 0);

    const SampleFrame* getData(const uint64_t offset = 0) const;

    void setData(
        const SampleFrame* data, 
        const uint64_t size
    );

    uint64_t getSize() const;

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
