#pragma once

#include <algorithm>

#include "Track.hpp"
#include "AudioClip.hpp"

/*
    AudioTrack:
    - Holds the audio clips placed on it and renders them
    - Doesn't own the clips: the engine creates and deletes them
    - Enforces placement rules on moves and resizes; the engine resolves
      overlaps afterwards
*/
class AudioTrack : public Track {
public:
    AudioTrack() = default;
    ~AudioTrack() override = default;

    bool addClip(Clip* clip) override;
    void removeClip(const Clip* clip) override;

    Clip* getClipAt(const uint64_t position) const override;
    std::vector<Clip*> getClipsInRange(
        const uint64_t start,
        const uint64_t end
    ) const override;

    bool moveClip(Clip* clip, const int64_t offset) override;
    bool resizeClipStart(Clip* clip, const int64_t amount) override;
    bool resizeClipEnd(Clip* clip, const int64_t amount) override;

    void render(const uint64_t playhead, uint64_t frameCount) override;

    MediaType getType() const override { return MediaType::AUDIO; }

private:
    std::vector<AudioClip*> m_clips;

    void resizeClipStartTo(AudioClip* clip, const uint64_t newStart);
    bool ownsClip(const Clip* clip);
};
