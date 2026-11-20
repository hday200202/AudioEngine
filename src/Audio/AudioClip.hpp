#pragma once

#include <algorithm>

#include "AudioSource.hpp"
#include "Clip.hpp"
#include "Samples.hpp"

/*
    AudioClip:
    - A window into an AudioSource with its own start, end, and offset
*/
class AudioClip : public Clip {
public:
    AudioClip() = delete;

    AudioClip(
        AudioSource& source, 
        uint64_t start      = 0, 
        uint64_t offset     = 0, 
        uint64_t end        = 0
    );

    void setAudioSource(
        AudioSource& source,
        uint64_t start      = 0, 
        uint64_t offset     = 0, 
        uint64_t end        = 0
    );

    const ClipSamples fetchSamples(const uint64_t playhead, const uint64_t bufferSize) const;

    AudioSource& getSource() { return *m_source; }
    const AudioSource& getSource() const { return *m_source; }

    uint64_t getRemainingSamples(const uint64_t playhead) const;

    MediaType getType() const override { return MediaType::AUDIO; }

private:
    AudioSource*    m_source    = nullptr;

    void setOffset(const uint64_t offset) override;

    friend class AudioTrack;
};
