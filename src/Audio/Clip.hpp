#pragma once

#include <cstdint>
#include <algorithm>
#include <atomic>

struct ClipID {
    uint32_t index = UINT32_MAX;
    uint32_t generation = 0;
};

/*
    MediaType:
    - What a track or clip holds; a clip can only go on a track of the same type
*/
enum class MediaType { AUDIO, MIDI };

/*
    Clip:
    - Abstract base for every clip type (AudioClip; MIDI later)
    - A region of the timeline [start, end) reading its source from offset
    - Positions change only through the clip's track (placement rules),
      during structural edits under the engine lock
    - Gain, pan and fade times are atomic, so they can change during playback
*/
class Clip {
public:
    Clip() = default;
    virtual ~Clip() = default;

    virtual MediaType getType() const = 0;

    ClipID          getID()     const   { return m_id; }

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

    std::atomic<float>          m_gain      = 1.f;
    std::atomic<float>          m_pan       = 0.f;          // centered

    ClipID                      m_id        = {};

    // Fade lengths at the clip's edges, applied in AudioTrack::render
    std::atomic<float>          m_fadeInMS  = 4.f;
    std::atomic<float>          m_fadeOutMS = 4.f;

    void            setStart(const uint64_t start);
    virtual void    setOffset(const uint64_t offset)    = 0;
    void            setEnd(const uint64_t end)         { m_end = end; }

private:
    void            setID(const ClipID id)             { m_id = id; }

    friend class AudioEngine;
    friend class Track;
};
