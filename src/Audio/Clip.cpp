#include "Clip.hpp"


/* clamped [0, 2] */
void Clip::setGain(const float gain) { m_gain = std::clamp(gain, 0.f, 2.f); }


/* clamped [-1, 1] */
void Clip::setPan(const float pan) { m_pan = std::clamp(pan, -1.f, 1.f); }


/*
    setStart(start):
    - Move the whole clip: end shifts by the same amount, keeping the length
    - Unsigned wrap-around makes the shift correct in both directions
*/
void Clip::setStart(const uint64_t start) {
    int64_t movedAmount = start - m_start;
    m_start = start;
    m_end += movedAmount;
}
