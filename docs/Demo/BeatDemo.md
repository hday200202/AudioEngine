# BeatDemo

Source: [BeatDemo.hpp](../../src/Demo/BeatDemo.hpp) · [BeatDemo.cpp](../../src/Demo/BeatDemo.cpp) · Up: [Documentation index](../README.md)

A listening and load test for the [engine](../Audio/AudioEngine.md). [main.cpp](../main.md) runs it after the test suite passes:

```cpp
bool runBeatDemo(AudioEngine& engine, uint64_t blockFrames);
```

`blockFrames` is the engine's buffer size, used to report edit times as a fraction of one audio block. It returns `false` if a sample couldn't be written or loaded.

## What it does

1. **Synthesizes 12 samples** and writes them to `bin/samples/` as stereo `f32` WAV files with miniaudio's encoder: kick, snare, closed and open hat, four bass notes and four pad chords. It then loads them with [`loadAudioSource`](../Audio/AudioEngine.md#sources), so the real loading path is used. The noise is seeded, so every run sounds the same, and the files stay on disk for reuse.
2. **Builds a 16-bar beat at 120 BPM:** 6 tracks and about 320 clips, placed on a 16th-note grid.
3. **Plays it while editing**, then prints timing statistics and removes its tracks.

## What it exercises

| Engine feature | How |
|---|---|
| [Overwrite](../Audio/AudioEngine.md#overwrite) (tail trim) | Open hats are choked by the next hat; the odd-bar kick pickup trims the previous kick |
| Overwrite (replace, head trim) | A snare roll is added into bar 12 during playback, on top of the existing snares |
| Clip `end` shorter than the source | Bass notes are cut to 2–4 steps from a longer sample |
| [`resizeClipEnd`](../Audio/AudioEngine.md#clips) during playback | The last pad chord is cut from two bars to one |
| Clip gain | Hat accents, ghost hats and the ghost snare |
| Track gain/pan [atomics](../Audio/AudioEngine.md#threading) | Hat gain and pad pan are swept every loop iteration (~1 ms) |
| Mute during playback | Kick and bass drop out for bars 13–14 |
| [Lock](../Audio/AudioEngine.md#threading) contention | Every loop: a clip is added and removed, and another is moved, on a muted track far past the song's end |
| [Rendering](../Audio/AudioTrack.md#rendering) | Pad chords are wide stereo (detuned left/right); every block renders all 320 clips |

## Reading the results

```
Structural edits (lock): 4258 calls, avg 7.6 us, max 88.2 us (0.8% of one block)
Parameter edits (atomic): 4258 calls, avg 1.1 us, max 33.2 us (0.3% of one block)
```

A structural edit holds the engine lock for about as long as it takes. The audio thread [waits up to 500 µs](../Audio/AudioEngine.md#threading) for it, which covers every edit time measured here, so blocks are only skipped if the main thread is paused while holding the lock. Listen for clicks or short dropouts:

- **None heard:** expected. The fades remove clip-edge clicks and the bounded wait removes skipped blocks.
- **A small click at bar 13 or 15:** the mute toggles. Mute isn't ramped yet (see [TODO.md](../../TODO.md)).
- **Random short gaps:** skipped blocks. If they come back, the planned fix is the render-list swap in the TODO.

The timings above are from a release build. Debug builds are roughly twice as slow.

## Notes

- Track gains are kept low for headroom, because kick, bass, hats and pad can peak on the same step. The engine doesn't limit its output, so a sum above 1.0 would clip, and the distortion would sound like an engine fault.
- The arrangement edits are timed by wall clock, not by the engine's playhead (which isn't exposed). They're made a few bars ahead of where they play, so they're heard on time either way.
