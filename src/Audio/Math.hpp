#pragma once

#include <algorithm>

inline float sCurve(float t) {
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3 - (2 * t));
}