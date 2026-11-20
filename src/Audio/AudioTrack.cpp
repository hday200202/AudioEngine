#include "AudioTrack.hpp"


/*
    addClip(clip):
    - Add an audio clip and overwrite any overlapping clips
*/
bool AudioTrack::addClip(Clip* clip) {
    if (clip->getType() != MediaType::AUDIO) return false;
    if (ownsClip(clip)) return false;
    m_clips.push_back(static_cast<AudioClip*>(clip));
    // overwriteIfOverlap(static_cast<AudioClip*>(clip));
    return true;
}


/*
    removeClip(clip):
    - Detach a clip without deleting it
*/
void AudioTrack::removeClip(const Clip* clip) {
    m_clips.erase(std::remove(m_clips.begin(), m_clips.end(), clip), m_clips.end());
}


/*
    getClipAt(position):
    - Find the clip at a timeline position
*/
Clip* AudioTrack::getClipAt(const uint64_t position) const {
    for (auto* clip : m_clips)
        if (clip->getStart() <= position && position < clip->getEnd())
            return clip;
    return nullptr;
}


/*
    getClipsInRange(start, end):
    - Find clips overlapping a timeline range
*/
std::vector<Clip*> AudioTrack::getClipsInRange(
    const uint64_t start,
    const uint64_t end
) const {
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
bool AudioTrack::moveClip(Clip* clip, const int64_t offset) {
    if (!ownsClip(clip)) return false;
    uint64_t newStart = clip->getStart();
    if (offset < 0) {
        const uint64_t distance = uint64_t(-(offset + 1)) + 1;
        if (distance > newStart) return false;
        newStart -= distance;
    }
    else newStart += uint64_t(offset);

    static_cast<AudioClip*>(clip)->setStart(newStart);
    // overwriteIfOverlap(static_cast<const AudioClip*>(clip));
    return true;
}


/*
    resizeClipStart(clip, amount):
    - Trim or extend the start of a clip
*/
bool AudioTrack::resizeClipStart(Clip* clip, const int64_t amount) {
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

    // overwriteIfOverlap(static_cast<const AudioClip*>(clip));
    return true;
}


/*
    resizeClipEnd(clip, amount):
    - Trim or extend the end of a clip
*/
bool AudioTrack::resizeClipEnd(Clip* clip, const int64_t amount) {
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
    // overwriteIfOverlap(static_cast<const AudioClip*>(clip));
    return true;
}


/*
    render(playhead, frameCount):
    - Render the clips into the track's buffer with gain and pan
*/
void AudioTrack::render(const uint64_t playhead, uint64_t frameCount) {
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


/*
    resizeClipStartTo(clip, newStart):
    - Adjust the clip start and source offset while preserving its end
*/
void AudioTrack::resizeClipStartTo(AudioClip* clip, const uint64_t newStart) {
    const uint64_t prevStart = clip->getStart();
    const uint64_t prevEnd = clip->getEnd();
    uint64_t newOffset = clip->getOffset();

    if (newStart < prevStart) newOffset -= prevStart - newStart;
    else newOffset += newStart - prevStart;

    clip->setStart(newStart);
    clip->setOffset(newOffset);
    clip->setEnd(prevEnd);
}


bool AudioTrack::ownsClip(const Clip* clip) { return std::find(m_clips.begin(), m_clips.end(), clip) != m_clips.end(); }
