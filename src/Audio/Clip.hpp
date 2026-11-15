#pragma once

#include <cstdint>
#include <algorithm>

struct ClipID {
    uint32_t index = UINT32_MAX;
    uint32_t generation = 0;
};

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

    void            setGain(const float gain);

    void            setPan(const float pan);

protected:
    uint64_t        m_start     = 0;            // start of clip in timeline
    uint64_t        m_offset    = 0;            // offset into audio or midi source
    uint64_t        m_end       = 0;            // end of clip in timeline

    float           m_gain      = 1.f;
    float           m_pan       = 0.f;          // centered

    void            setStart(const uint64_t start);
    virtual void    setOffset(const uint64_t offset)    = 0;
    void            setEnd(const uint64_t end)         { m_end = end; }
};
