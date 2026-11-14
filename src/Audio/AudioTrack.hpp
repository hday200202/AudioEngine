#pragma once

#include <algorithm>

#include "Track.hpp"
#include "AudioClip.hpp"

/*
    AudioTrack:
    - Owns and renders audio clips on the timeline
*/
class AudioTrack : public Track {
public:
    AudioTrack() = default;
    ~AudioTrack() { for (auto* clip : m_clips) delete clip; m_clips.clear(); }


    /*
        addClip(clip):
        - Add an audio clip and overwrite any overlapping clips
    */
    bool addClip(Clip* clip) override {
        if (clip->getType() != ClipType::AUDIO) return false;
        if (getClipAt(clip->getStart()) == clip) return false;
        m_clips.push_back(static_cast<AudioClip*>(clip));
        overwriteIfOverlap(static_cast<AudioClip*>(clip));
        return true;
    }


    /*
        removeClip(clip):
        - Detach a clip without deleting it
    */
    void removeClip(const Clip* clip) override {
        m_clips.erase(std::remove(m_clips.begin(), m_clips.end(), clip), m_clips.end());
    }


    /*
        getClipAt(position):
        - Find the clip at a timeline position
    */
    Clip* getClipAt(const uint64_t position) const override {
        for (auto* clip : m_clips)
            if (clip->getStart() <= position && position < clip->getEnd())
                return clip;
        return nullptr;
    }


    /*
        getClipsInRange(start, end):
        - Find clips overlapping a timeline range
    */
    std::vector<Clip*> getClipsInRange(
        const uint64_t start,
        const uint64_t end
    ) const override {
        std::vector<Clip*> clipsInRange;

        for (auto* clip : m_clips) {
            if (
                (clip->getStart()   > start && clip->getStart() < end) ||   // left edge within range
                (clip->getEnd()     > start && clip->getEnd()   < end) ||   // right edge within range
                (clip->getStart()  <= start && clip->getEnd()  >= end)      // clip covers range
            ) clipsInRange.push_back(clip);
        }

        return clipsInRange;
    }


    /*
        moveClip(clip, offset):
        - Move a clip along the timeline and resolve overlaps
    */
    bool moveClip(Clip* clip, const int64_t offset) override {
        if (!ownsClip(clip)) return false;
        uint64_t newStart = clip->getStart();
        if (offset < 0) {
            const uint64_t distance = uint64_t(-(offset + 1)) + 1;
            if (distance > newStart) return false;
            newStart -= distance;
        }
        else newStart += uint64_t(offset);

        static_cast<AudioClip*>(clip)->setStart(newStart);
        overwriteIfOverlap(static_cast<const AudioClip*>(clip));
        return true;
    }


    /*
        resizeClipStart(clip, amount):
        - Trim or extend the start of a clip
    */
    bool resizeClipStart(Clip* clip, const int64_t amount) override {
        if (!ownsClip(clip)) return false;
        if (amount > 0) {
            const uint64_t distance = uint64_t(amount);
            const uint64_t length = clip->getEnd() - clip->getStart();

            if (distance >= length) return false;
        }

        if (amount < 0) {
            const uint64_t distance = uint64_t(-(amount + 1)) + 1;

            if (
                distance > clip->getStart() ||
                distance > clip->getOffset()
            ) return false;
        }

        uint64_t newStart = clip->getStart();
        if (amount < 0) newStart -= uint64_t(-(amount + 1)) + 1;
        else newStart += uint64_t(amount);

        resizeClipStartTo(static_cast<AudioClip*>(clip), newStart);

        overwriteIfOverlap(static_cast<const AudioClip*>(clip));
        return true;
    }


    /*
        resizeClipEnd(clip, amount):
        - Trim or extend the end of a clip
    */
    bool resizeClipEnd(Clip* clip, const int64_t amount) override {
        if (!ownsClip(clip)) return false;
        uint64_t newEnd = clip->getEnd();

        if (amount < 0) {
            const uint64_t distance = uint64_t(-(amount + 1)) + 1;
            const uint64_t length = newEnd - clip->getStart();

            if (distance >= length) return false;
            newEnd -= distance;
        }
        else newEnd += uint64_t(amount);

        static_cast<AudioClip*>(clip)->setEnd(newEnd);
        overwriteIfOverlap(static_cast<const AudioClip*>(clip));
        return true;
    }


    /*
        render(playhead, frameCount):
        - Render the clips into the track's buffer with gain and pan
    */
    void render(const uint64_t playhead, uint64_t frameCount) override {
        std::fill_n(m_buffer.begin(), frameCount, SampleFrame{});

        for (auto* clip : m_clips) {
            auto fetched = clip->fetchSamples(playhead, frameCount);
            if (fetched.count == 0) continue;

            const float clipPan = clip->getPan();
            const float trackPan = getPan();
            const float gain = clip->getGain() * getGain();

            const float leftGain = gain
                * (1.f - std::max(0.f, clipPan))
                * (1.f - std::max(0.f, trackPan));
            
            const float rightGain = gain
                * (1.f + std::min(0.f, clipPan))
                * (1.f + std::min(0.f, trackPan));

            for (uint64_t i = 0; i < fetched.count; ++i) {
                auto& output = m_buffer[fetched.bufferOffset + i];
                const auto& input = fetched.samples[i];

                output.left += input.left * leftGain;
                output.right += input.right * rightGain;
            }
        }
    }

    TrackType getType() const override { return TrackType::AUDIO; }

private:
    std::vector<AudioClip*> m_clips;

    /*
        resizeClipStartTo(clip, newStart):
        - Adjust the clip start and source offset while preserving its end
    */
    void resizeClipStartTo(AudioClip* clip, const uint64_t newStart) {
        const uint64_t prevStart = clip->getStart();
        const uint64_t prevEnd = clip->getEnd();
        uint64_t newOffset = clip->getOffset();

        if (newStart < prevStart) newOffset -= prevStart - newStart;
        else newOffset += newStart - prevStart;

        clip->setStart(newStart);
        clip->setOffset(newOffset);
        clip->setEnd(prevEnd);
    }


    /*
        overwriteIfOverlap(clip):
        - Trim, split, or delete other clips overlapped by this clip
    */
    void overwriteIfOverlap(const AudioClip* clip) {
        auto clips = getClipsInRange(clip->getStart(), clip->getEnd());

        /*
            4 cases:
            - New Clip overwrites end
            - New Clip overwrites start
            - new Clip overwrites whole clip
            - new Clip overwrites inner range
        */
        for (auto* aClip : clips) {
            if (aClip == clip) continue;
            if (
                aClip->getEnd()     <=  clip->getEnd()      &&
                aClip->getStart()   <   clip->getStart()
            ) static_cast<AudioClip*>(aClip)->setEnd(clip->getStart());
            else if (
                aClip->getStart()   >= clip->getStart()     &&
                aClip->getEnd()     >  clip->getEnd()
            ) resizeClipStartTo(static_cast<AudioClip*>(aClip), clip->getEnd());
            else if (
                aClip->getStart()   >= clip->getStart()     &&
                aClip->getEnd()     <= clip->getEnd()
            ) {
                removeClip(aClip);
                delete aClip;
            }
            else if (
                aClip->getStart()   < clip->getStart()      &&
                aClip->getEnd()     > clip->getEnd()
            ) {
                auto cast = static_cast<AudioClip*>(aClip);

                AudioClip* newClip = new AudioClip(
                    cast->getSource(),
                    cast->getStart(),
                    cast->getOffset(),
                    cast->getEnd()
                );

                resizeClipStartTo(newClip, clip->getEnd());
                newClip->setGain(aClip->getGain());
                newClip->setPan(aClip->getPan());

                static_cast<AudioClip*>(aClip)->setEnd(clip->getStart());
                m_clips.push_back(newClip);
            }
        }
    }

    bool ownsClip(const Clip* clip) 
    { return std::find(m_clips.begin(), m_clips.end(), clip) != m_clips.end(); }
};
