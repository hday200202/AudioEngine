#pragma once

#include <vector>
#include <string>

#include "Clip.hpp"
#include "Samples.hpp"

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

    virtual bool moveClip(const Clip* clip, const int64_t position) = 0;
    virtual bool resizeClipStart(const Clip* clip, const int64_t amount) = 0;
    virtual bool resizeClipEnd(const Clip* clip, const int64_t amount) = 0;

    virtual void process(const SampleBuffer& buffer) = 0;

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

private:
    float m_gain = 1.f;
    float m_pan = 0.f;
    bool m_mute = false;
    bool m_solo = false;

    std::string m_name = "";
};