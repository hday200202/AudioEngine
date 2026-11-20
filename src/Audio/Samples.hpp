#pragma once

#include <cstdint>

/*
    SampleFrame:
    - A single sample pair for left and right channels
*/
struct SampleFrame { 
    float left = 0.f; 
    float right = 0.f; 
};



/*
    ClipSamples:
    - What AudioClip::fetchSamples returns for one block
    - samples = pointer into the source at the first frame to play
    - count = how many frames to play (0 when there's nothing to play)
    - bufferOffset = where in the block those frames start
*/
struct ClipSamples { 
    const SampleFrame* samples = nullptr; 
    uint64_t count = 0; 
    uint64_t bufferOffset = 0;
};



/*
    SampleBuffer:
    - A destination block: a frame array, its size in frames, and the
      playhead at its first frame
    - The engine wraps the device's output in one and passes it to each
      track's mixInto
*/
struct SampleBuffer { 
    SampleFrame* samples = nullptr; 
    uint64_t size = 0; 
    uint64_t playhead = 0;
};