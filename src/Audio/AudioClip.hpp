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


    /*
        AudioClip(source, start, offset, end):
        - source = audio data to read from
        - start = start of clip in timeline
        - offset = where this clip starts in the audio source
        - end = end of clip in timeline
    */
    AudioClip(
        AudioSource& source, 
        uint64_t start      = 0, 
        uint64_t offset     = 0, 
        uint64_t end        = 0
    ) { setAudioSource(source, start, offset, end); }


    /*
        setAudioSource(source, start, offset, end):
        - source = audio data to read from
        - start = start of clip in timeline
        - offset = where this clip starts in the audio source
        - end = end of clip in timeline
    */
    void setAudioSource(
        AudioSource& source,
        uint64_t start      = 0, 
        uint64_t offset     = 0, 
        uint64_t end        = 0
    ) {
        m_source    = &source;
        m_start     = start;
        m_offset    = offset < source.getSize() ? offset : source.getSize();
        m_end       = end != 0 ? end : start + source.getSize() - m_offset;
    }

    /*
        fetchSamples(playhead):
        - playhead = where to start reading samples from
    */
    const ClipSamples fetchSamples(const uint64_t playhead, const uint64_t bufferSize) const {
        const uint64_t readStart = std::max(playhead, m_start);
        const uint64_t readEnd = std::min(playhead + bufferSize, m_end);

        if (readStart >= readEnd) return {};

        const uint64_t sourceOffset = m_offset + (readStart - m_start);
        const uint64_t count = std::min(
            readEnd - readStart, 
            getRemainingSamples(readStart)
        );

        if (count == 0) return {};

        return {
            m_source->getData(sourceOffset),
            count,
            readStart - playhead
        };
    }


    AudioSource& getSource() { return *m_source; }
    const AudioSource& getSource() const { return *m_source; }


    /*
        getRemainingSamples():
        - get the remaining sample count from the playhead until either the end of the clip or audio source whichever
          comes first.
        - returns 0 if the playhead is before the start of the clip, or after the end of the clip or audio source
        - returns 0 if the offset is at or past the end of the audio source (the clip is entirely silent)
    */
    uint64_t getRemainingSamples(const uint64_t playhead) const {
        if (m_offset >= m_source->getSize()) return 0;
        uint64_t minimum = std::min(m_end, m_start + m_source->getSize() - m_offset);
        if (playhead < m_start || playhead >= minimum) return 0;
        return minimum - playhead;
    }

    ClipType getType() const override { return ClipType::AUDIO; }

private:
    AudioSource*    m_source    = nullptr;

    /*
        setOffset(offset):
        - the offset may be at or past the end of the audio source; the clip
          is then silent (see getRemainingSamples), and trimming the start
          back out restores the audio at its original timeline position
    */
    void setOffset(const uint64_t offset) override
    { m_offset = offset; }

    friend class AudioTrack;
};