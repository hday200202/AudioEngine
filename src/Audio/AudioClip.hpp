#pragma once

#include <algorithm>

#include "AudioSource.hpp"


/*
    SampleBuffer:
    - A wrapper for a pointer into an audio source, and the remaining samples of this clip
    - remaining will always be 0 when samples is nullptr
*/
struct SampleBuffer { const SampleFrame* samples = nullptr; uint64_t remaining = 0; };


/*
    AudioClip:
    - A window into an AudioSource with its own start, end, and offset
*/
class AudioClip {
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
    const SampleBuffer fetchSamples(const uint64_t playhead) const {
        if (playhead < m_start || playhead >= m_end) return {};
        uint64_t newOffset = (playhead - m_start) + m_offset;
        return {m_source->getData(newOffset), getRemainingSamples(playhead)};
    }


    AudioSource& getSource() { return *m_source; }
    const AudioSource& getSource() const { return *m_source; }

    uint64_t    getStart()  const   { return m_start; }
    uint64_t    getOffset() const   { return m_offset; }
    uint64_t    getEnd()    const   { return m_end; }

    float       getGain()   const   { return m_gain; }
    float       getPan()    const   { return m_pan; }

    void        setStart(const uint64_t start)     { int64_t movedAmount = start - m_start; m_start = start; m_end += movedAmount; }
    void        setOffset(const uint64_t offset)   { m_offset = offset < m_source->getSize() ? offset : m_offset; }
    void        setEnd(const uint64_t end)         { m_end = end; }

    /* clamped [0, 2] */
    void        setGain(const float gain)  { m_gain = std::clamp(gain, 0.f, 2.f); }

    /* clamped [-1, 1] */
    void        setPan(const float pan)    { m_pan = std::clamp(pan, -1.f, 1.f); }


    /*
        getRemainingSamples():
        - get the remaining sample count from the playhead until either the end of the clip or audio source whichever
          comes first.
        - returns 0 if the playhead is before the start of the clip, or after the end of the clip or audio source
    */
    uint64_t getRemainingSamples(const uint64_t playhead) const {
        uint64_t minimum = std::min(m_end, m_start + m_source->getSize() - m_offset);
        if (playhead < m_start || playhead >= minimum) return 0;
        return minimum - playhead;
    }

private:
    AudioSource*    m_source    = nullptr;
    uint64_t        m_start     = 0;            // start of clip in timeline
    uint64_t        m_offset    = 0;            // offset into source
    uint64_t        m_end       = 0;            // end of clip in timeline

    float           m_gain      = 1.f;
    float           m_pan       = 0.f;          // centered
};