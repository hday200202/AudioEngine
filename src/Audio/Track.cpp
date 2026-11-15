#include "Track.hpp"


/*
    prepareBuffer(maxFrameCount):
    - Size the track buffer before audio processing begins
*/
void Track::prepareBuffer(const uint64_t maxFrameCount) {
    m_buffer.resize(maxFrameCount);
}


/*
    mixInto(buffer):
    - Add the rendered audio to a destination buffer unless muted
*/
void Track::mixInto(const SampleBuffer& buffer) {
    if (isMuted()) return;

    for (uint64_t i = 0; i < buffer.size; ++i) {
        buffer.samples[i].left += m_buffer[i].left;
        buffer.samples[i].right += m_buffer[i].right;
    }
}
