#pragma once

#include <cstdint>

class AudioEngine;

/*
    runBeatDemo(engine, blockFrames):
    - Synthesizes drum, bass and pad samples and writes them to bin/samples/
      as WAV files, then loads them through the engine
    - Builds a 16-bar beat (6 tracks, a few hundred clips) and plays it
    - While playing, makes live edits: parameter sweeps every loop, constant
      structural edits on a muted track, and a few audible arrangement changes
    - blockFrames = the engine's buffer size, used to compare edit times
      against the length of one audio block
    - Returns false if a sample couldn't be written or loaded
*/
bool runBeatDemo(AudioEngine& engine, uint64_t blockFrames);
