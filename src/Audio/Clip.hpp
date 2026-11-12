#pragma once

#include <cstdint>
#include <algorithm>

enum class ClipType { AUDIO, MIDI };

class Clip {
public:
    Clip() = default;
    virtual ~Clip() = default;

    virtual ClipType getType() const = 0;

    uint64_t        getStart()  const   { return m_start; }
    uint64_t        getOffset() const   { return m_offset; }
    uint64_t        getEnd()    const   { return m_end; }

    float           getGain()   const   { return m_gain; }
    float           getPan()    const   { return m_pan; }

    /* clamped [0, 2] */
    void            setGain(const float gain)  { m_gain = std::clamp(gain, 0.f, 2.f); }

    /* clamped [-1, 1] */
    void            setPan(const float pan)    { m_pan = std::clamp(pan, -1.f, 1.f); }

protected:
    uint64_t        m_start     = 0;            // start of clip in timeline
    uint64_t        m_offset    = 0;            // offset into audio or midi source
    uint64_t        m_end       = 0;            // end of clip in timeline

    float           m_gain      = 1.f;
    float           m_pan       = 0.f;          // centered

    void            setStart(const uint64_t start)     { int64_t movedAmount = start - m_start; m_start = start; m_end += movedAmount; }
    virtual void    setOffset(const uint64_t offset)    = 0;
    void            setEnd(const uint64_t end)         { m_end = end; }
};