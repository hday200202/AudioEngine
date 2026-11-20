#include "AudioClip.hpp"


/*
    AudioClip(source, start, offset, end):
    - source = audio data to read from
    - start = start of clip in timeline
    - offset = where this clip starts in the audio source
    - end = end of clip in timeline
*/
AudioClip::AudioClip(
    AudioSource& source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) { setAudioSource(source, start, offset, end); }


/*
    setAudioSource(source, start, offset, end):
    - source = audio data to read from
    - start = start of clip in timeline
    - offset = where this clip starts in the audio source
    - end = end of clip in timeline
    - offset is clamped to the source's size
    - end = 0 means "to the end of the source": start + size - offset
*/
void AudioClip::setAudioSource(
    AudioSource& source,
    uint64_t start,
    uint64_t offset,
    uint64_t end
) {
    m_source    = &source;
    m_start     = start;
    m_offset    = offset < source.getSize() ? offset : source.getSize();
    m_end       = end != 0 ? end : start + source.getSize() - m_offset;
}


/*
    fetchSamples(playhead, bufferSize):
    - Which part of the block [playhead, playhead + bufferSize) this clip
      covers, as a pointer into the source, a frame count, and where in the
      block those frames start
    - Returns {} (count 0) if the clip has nothing to play in this block
*/
const ClipSamples AudioClip::fetchSamples(const uint64_t playhead, const uint64_t bufferSize) const {
    const uint64_t readStart = std::max(playhead, m_start);
    const uint64_t readEnd = std::min(playhead + bufferSize, m_end);

    if (readStart >= readEnd) return {};

    const uint64_t sourceOffset = m_offset + (readStart - m_start);
    const uint64_t count = std::min(
        readEnd - readStart,
        getRemainingSamples(readStart)
    );

    if (count == 0) return {};

    return {
        m_source->getData(sourceOffset),
        count,
        readStart - playhead
    };
}


/*
    getRemainingSamples():
    - get the remaining sample count from the playhead until either the end of the clip or audio source whichever
      comes first.
    - returns 0 if the playhead is before the start of the clip, or after the end of the clip or audio source
    - returns 0 if the offset is at or past the end of the audio source (the clip is entirely silent)
*/
uint64_t AudioClip::getRemainingSamples(const uint64_t playhead) const {
    if (m_offset >= m_source->getSize()) return 0;
    uint64_t minimum = std::min(m_end, m_start + m_source->getSize() - m_offset);
    if (playhead < m_start || playhead >= minimum) return 0;
    return minimum - playhead;
}


/*
    setOffset(offset):
    - the offset may be at or past the end of the audio source; the clip
      is then silent (see getRemainingSamples), and trimming the start
      back out restores the audio at its original timeline position
*/
void AudioClip::setOffset(const uint64_t offset) { m_offset = offset; }
