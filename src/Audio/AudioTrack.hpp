#pragma once

#include "Track.hpp"
#include "AudioClip.hpp"

class AudioTrack : public Track {
public:
    AudioTrack() = default;
    ~AudioTrack() { for (auto* clip : m_clips) delete clip; m_clips.clear(); }


    bool addClip(Clip* clip) override {
        if (clip->getType() != ClipType::AUDIO) return false;
        m_clips.push_back(static_cast<AudioClip*>(clip));
        overwriteIfOverlap(static_cast<AudioClip*>(clip));
        return true;
    }


    void removeClip(const Clip* clip) override {
        // bool removed = false;
        // for (size_t i = 0; i < m_clips.size(); ++i) {
        //     if (!removed) if (m_clips[i] == clip) m_clips[i] = nullptr;
        //     else m_clips[i-1] = m_clips[i];
        // }
        // m_clips[m_clips.size() - 1] = nullptr;

        m_clips.erase(std::remove(m_clips.begin(), m_clips.end(), clip), m_clips.end());
    }

    Clip* getClipAt(const uint64_t position) const override {
        for (auto* clip : m_clips)
            if (clip->getStart() <= position && position < clip->getEnd()) 
                return clip;
        return nullptr;
    }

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

private:
    std::vector<AudioClip*> m_clips;

    void overwriteIfOverlap(const AudioClip* clip) {
        // TODO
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
            ) {
                auto resized    = static_cast<AudioClip*>(aClip);
                auto prevStart  = resized->getStart();
                auto prevOffset = resized->getOffset();
                auto prevEnd    = resized->getEnd();
                auto newStart   = clip->getEnd();
                auto newOffset  = prevOffset + newStart - prevStart;

                resized->setStart(newStart);
                resized->setOffset(newOffset);
                resized->setEnd(prevEnd);
            }
            // else if ()
        }
    }
};