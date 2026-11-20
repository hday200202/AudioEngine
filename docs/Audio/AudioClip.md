# AudioClip

Source: [AudioClip.hpp](../../src/Audio/AudioClip.hpp) · [AudioClip.cpp](../../src/Audio/AudioClip.cpp) · Up: [Documentation index](../README.md) · Base: [Clip](Clip.md)

A [Clip](Clip.md) that plays part of an [AudioSource](AudioSource.md). It's a window: it holds a pointer to the source's data and never copies it, so many clips can share one source.

## The window model

```
source:    |----------------------------------------|
                   ^ offset
timeline:          [ start ............ end )
```

Timeline frame `start + i` plays source frame `offset + i`.

- **Trimming the left edge** moves `start` and `offset` together, so the audio stays where it was on the timeline. This is done by [`resizeClipStart`](AudioTrack.md#placement-rules).
- **Running past the source:** if `end` goes beyond the source's last frame, the extra part is silent.
- **Offset at or past the end:** the whole clip is silent. Trimming the start back out restores the audio at its original timeline position.

## Construction

```cpp
AudioClip(AudioSource& source, uint64_t start = 0, uint64_t offset = 0, uint64_t end = 0);
```

`setAudioSource` (also called by the constructor) applies two defaults:

- `offset` is clamped to the source's size.
- `end = 0` means "to the end of the source", so `end` becomes `start + size - offset`.

The [engine](AudioEngine.md#clips) is what creates clips (`addAudioClip`), and it records the clip's source ID in its [ClipEntry](AudioEngine.md#clipentry).

## Fetching samples

```cpp
const ClipSamples fetchSamples(uint64_t playhead, uint64_t bufferSize) const;
```

Called by [AudioTrack::render](AudioTrack.md#rendering) for each block. It works out which part of the block `[playhead, playhead + bufferSize)` this clip covers, and returns a [`ClipSamples`](Samples.md#clipsamples):

| Field | Meaning |
|---|---|
| `samples` | Pointer into the source at the first frame to play |
| `count` | How many frames to play |
| `bufferOffset` | Where in the block those frames start (non-zero when the clip starts mid-block) |

If the clip has nothing to play in this block (out of range, past its end, or past the end of its source), it returns `{}` with `count == 0`.

`getRemainingSamples(playhead)` caps `count`. It returns how many frames are left from `playhead` until the clip's end or the source's end, whichever comes first, or `0` outside that range.

## Source access

`getSource()` returns the source by reference. The engine doesn't use it to identify a clip's source: it reads the stored `AudioSourceID` from the clip's [ClipEntry](AudioEngine.md#clipentry) instead.

## See also

- [Clip](Clip.md): base class, position and parameters
- [AudioSource](AudioSource.md): where the samples come from
- [AudioTrack](AudioTrack.md): places and renders audio clips
