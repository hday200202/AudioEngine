#pragma once

#include <algorithm>
#include <vector>
#include <string>

#include "Clip.hpp"
#include "Samples.hpp"

enum class TrackType { AUDIO, MIDI };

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

    
    /*
        prepareBuffer(maxFrameCount):
        - Size the track buffer before audio processing begins
    */
    void prepareBuffer(const uint64_t maxFrameCount) {
        m_buffer.resize(maxFrameCount);
    }


    /*
        mixInto(buffer):
        - Add the rendered audio to a destination buffer unless muted
    */
    void mixInto(const SampleBuffer& buffer) {
        if (isMuted()) return;

        for (uint64_t i = 0; i < buffer.size; ++i) {
            buffer.samples[i].left += m_buffer[i].left;
            buffer.samples[i].right += m_buffer[i].right;
        }
    }


    /*
        render(playhead, frameCount):
        - Fill the track's buffer for a block at the playhead
    */
    virtual void render(const uint64_t playhead, uint64_t frameCount) = 0;

    virtual TrackType getType() const = 0;

protected:
    std::vector<SampleFrame> m_buffer;

private:
    float m_gain = 1.f;
    float m_pan = 0.f;
    bool m_mute = false;
    bool m_solo = false;

    std::string m_name = "";
};