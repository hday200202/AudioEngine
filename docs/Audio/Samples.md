# Samples

Source: [Samples.hpp](../../src/Audio/Samples.hpp) · Up: [Documentation index](../README.md)

Plain structs for passing audio around. No behaviour.

## SampleFrame

```cpp
struct SampleFrame { float left = 0.f; float right = 0.f; };
```

One stereo frame. The engine measures every position and length in these units (see [Frames, not samples](../README.md#frames-not-samples)).

Its layout matches miniaudio's interleaved stereo `f32` buffer, so the [engine](AudioEngine.md#rendering) casts the device's output pointer to `SampleFrame*`, and [sources](AudioSource.md#decoding) store their decoded data as `SampleFrame`s.

## ClipSamples

```cpp
struct ClipSamples { const SampleFrame* samples = nullptr; uint64_t count = 0; uint64_t bufferOffset = 0; };
```

What [`AudioClip::fetchSamples`](AudioClip.md#fetching-samples) returns: where to read in the source (`samples`), how many frames (`count`), and where in the current block they go (`bufferOffset`). An empty result has `count == 0`.

## SampleBuffer

```cpp
struct SampleBuffer { SampleFrame* samples = nullptr; uint64_t size = 0; uint64_t playhead = 0; };
```

A destination block: a buffer pointer, its size in frames, and the playhead at its first frame. The engine wraps the device's output in one and passes it to [`Track::mixInto`](Track.md#buffer-and-mixing).

The comment in the header still mentions a sample rate field and a per-track "process" function. Both are out of date (see [TODO.md](../../TODO.md)).
