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
    - A wrapper for a pointer into an audio source, and the remaining samples 
      of this clip
    - remaining will always be 0 when samples is nullptr
*/
struct ClipSamples { 
    const SampleFrame* samples = nullptr; 
    uint64_t count = 0; 
    uint64_t bufferOffset = 0;
};



/*
    SampleBuffer:
    - A wrapper for a pointer to a sample array, the size of the buffer, the 
      playhead position, and the current engine sample rate
    - A SampleBuffer gets passed down through each track's process function
      in which each track handles writing its audio data to the samples
      array
*/
struct SampleBuffer { 
    SampleFrame* samples = nullptr; 
    uint64_t size = 0; 
    uint64_t playhead = 0;
    uint32_t sampleRate = 48000;
};