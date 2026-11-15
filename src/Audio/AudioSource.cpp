#include "AudioSource.hpp"

#include <iostream>
#include <miniaudio.h>


/*
    AudioSource(filePath, channels, sampleRate):
    - instantiate an AudioSource with decoded audio data from a file
    - optional sampleRate param, leave it to use the audio file's config
*/
AudioSource::AudioSource(const std::string& filePath) {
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
SampleFrame* AudioSource::getData(const uint64_t offset) {
    if (offset < getSize())
        return &m_data[offset];
    return nullptr;
}


/*
    getData(): const overload
    - retreive sample data starting at offset
*/
const SampleFrame* AudioSource::getData(const uint64_t offset) const {
    if (offset < getSize())
        return &m_data[offset];
    return nullptr;
}


/*
    setData():
    - load audio data from memory
    - size = total number of SampleFrames
*/
void AudioSource::setData(
    const SampleFrame* data,
    const uint64_t size
) { m_data.assign(data, data + size); m_loaded = true; }


/*
    getSize():
    - returns the total number of sample frames
*/
uint64_t AudioSource::getSize() const { return m_data.size(); }
