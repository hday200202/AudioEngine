#pragma once

#include <algorithm>
#include <vector>
#include <string>
#include <atomic>

#include "Clip.hpp"
#include "Samples.hpp"

struct TrackID {
    uint32_t index = UINT32_MAX;
    uint32_t generation = 0;
};

/*
    Track:
    - Abstract base for every track type (AudioTrack; MIDI later)
    - Holds mixer parameters (atomic, so they can change during playback)
      and its own render buffer
    - Holds pointers to its clips but never owns or deletes them
*/
class Track {
public:
    Track() = default;
    virtual ~Track() = default;

    Track(const Track&) = delete;
    Track(const Track&&) = delete;

    virtual bool addClip(Clip* clip) = 0;
    virtual void removeClip(const Clip* clip) = 0;
    virtual Clip* getClipAt(const uint64_t position) const = 0;
    virtual std::vector<Clip*> getClipsInRange(const uint64_t start, const uint64_t end) const = 0;

    virtual bool moveClip(Clip* clip, const int64_t offset) = 0;
    virtual bool resizeClipStart(Clip* clip, const int64_t amount) = 0;
    virtual bool resizeClipEnd(Clip* clip, const int64_t amount) = 0;

    float getGain() const { return m_gain; }
    float getPan() const { return m_pan; }

    void setGain(const float gain) { m_gain = std::clamp(gain, 0.f, 2.f); }
    void setPan(const float pan) { m_pan = std::clamp(pan, -1.f, 1.f); }

    bool isMuted() const { return m_mute; }
    bool isSoloed() const { return m_solo; }

    void setMute(const bool mute) { m_mute = mute; }
    void setSolo(const bool solo) { m_solo = solo; }

    const std::string& getName() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }

    void prepareBuffer(const uint64_t maxFrameCount);
    void mixInto(const SampleBuffer& buffer);
    virtual void render(const uint64_t playhead, uint64_t frameCount) = 0;

    virtual MediaType getType() const = 0;

protected:
    std::vector<SampleFrame> m_buffer;

private:
    std::atomic<float>  m_gain  = 1.f;
    std::atomic<float>  m_pan   = 0.f;
    std::atomic<bool>   m_mute  = false;
    std::atomic<bool>   m_solo  = false;

    std::string m_name = "";
};
