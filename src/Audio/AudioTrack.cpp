#include "AudioTrack.hpp"
#include "Math.hpp"


/*
    addClip(clip):
    - Attach an audio clip to this track
    - Returns false if it isn't an audio clip or is already on this track
    - Doesn't check overlaps; the engine overwrites afterwards
*/
bool AudioTrack::addClip(Clip* clip) {
    if (clip->getType() != MediaType::AUDIO) return false;
    if (ownsClip(clip)) return false;
    m_clips.push_back(static_cast<AudioClip*>(clip));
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
    - Shift a clip along the timeline by offset frames, keeping its length
      and source offset
    - Returns false if it would start before 0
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
    return true;
}


/*
    resizeClipStart(clip, amount):
    - Move a clip's start by amount frames (positive trims); the end stays
      and the source offset moves with the start
    - Returns false if it would leave no length, start before 0, or read
      before the source's first frame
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

    return true;
}


/*
    resizeClipEnd(clip, amount):
    - Move a clip's end by amount frames (negative trims)
    - Returns false if trimming would leave no length; extending past the
      end of the source is allowed (that part is silent)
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
    return true;
}


/*
    render(playhead, frameCount):
    - Runs on the audio thread: zero the buffer, then add each clip's
      samples for this block
    - Gain = clip gain x track gain; pan is balance (panning one way only
      turns the other channel down), applied for clip and track
    - Fades: each clip fades in/out over its fade time at its edges. The
      gain depends only on the frame's timeline position, so fades that
      span block boundaries need no state
*/
void AudioTrack::render(const uint64_t playhead, uint64_t frameCount) {
    std::fill_n(m_buffer.begin(), frameCount, SampleFrame{});

    for (auto* clip : m_clips) {
        auto fetched = clip->fetchSamples(playhead, frameCount);
        if (fetched.count == 0) continue;

        // Fade lengths in frames, capped so the two fades fit in the clip
        const uint64_t sampleRate = AudioSource::getSampleRate();
        uint64_t fadeIn = uint64_t(clip->m_fadeInMS * sampleRate / 1000.f);
        uint64_t fadeOut = uint64_t(clip->m_fadeOutMS * sampleRate / 1000.f);

        const uint64_t length = clip->getEnd() - clip->getStart();
        fadeIn = std::min(fadeIn, length / 2);
        fadeOut = std::min(fadeOut, length / 2);

        // Timeline position of the first fetched frame
        const uint64_t first = playhead + fetched.bufferOffset;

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

            uint64_t p = first + i;
            float fade = 1.f;

            if (p - clip->getStart() < fadeIn)
                fade *= sCurve(float(p - clip->getStart()) / fadeIn);

            if (clip->getEnd() - p < fadeOut)
                fade *= sCurve(float(clip->getEnd() - p) / fadeOut);

            output.left += input.left * leftGain * fade;
            output.right += input.right * rightGain * fade;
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


/*
    ownsClip(clip):
    - Whether this clip is on this track
*/
bool AudioTrack::ownsClip(const Clip* clip) { return std::find(m_clips.begin(), m_clips.end(), clip) != m_clips.end(); }
