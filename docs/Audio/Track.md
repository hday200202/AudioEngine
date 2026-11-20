# Track

Source: [Track.hpp](../../src/Audio/Track.hpp) · [Track.cpp](../../src/Audio/Track.cpp) · Up: [Documentation index](../README.md)

The abstract base for every track. It holds the mixer parameters and the render buffer, and declares the clip interface each track type implements. [AudioTrack](AudioTrack.md) is the only implementation so far; a MIDI track is planned.

Tracks are created, owned and deleted by the [engine](AudioEngine.md#tracks) and addressed by `TrackID`. They can't be copied or moved.

## TrackID

```cpp
struct TrackID { uint32_t index = UINT32_MAX; uint32_t generation = 0; };
```

See [AudioEngine: IDs and slot tables](AudioEngine.md#ids-and-slot-tables).

## Mixer parameters

| Parameter | Default | Range | Getter / setter |
|---|---|---|---|
| Gain | `1.0` | `[0, 2]`, clamped | `getGain` / `setGain` |
| Pan | `0.0` (centre) | `[-1, 1]`, clamped | `getPan` / `setPan` |
| Mute | `false` | | `isMuted` / `setMute` |
| Solo | `false` | | `isSoloed` / `setSolo` |
| Name | `""` | | `getName` / `setName` |

Gain, pan, mute and solo are `std::atomic`, so the main thread can change them while the audio thread renders (see [Threading](AudioEngine.md#threading)). The name is a plain `std::string`, because the audio thread never reads it.

How gain and pan are applied is covered in [AudioTrack: Rendering](AudioTrack.md#rendering). Solo is stored but not applied yet.

## Clip interface

Implemented by each track type. Every method takes the base `Clip*`, so the engine can treat all track types the same. A track holds pointers to its clips but never owns or deletes them.

| Method | Purpose |
|---|---|
| `addClip(clip)` | Place a clip on the track; `false` if it's the wrong type or already there |
| `removeClip(clip)` | Detach a clip (doesn't delete it) |
| `getClipAt(position)` | The clip covering `position`, or `nullptr` |
| `getClipsInRange(start, end)` | Clips overlapping `[start, end)` |
| `moveClip(clip, offset)` | Shift a clip along the timeline |
| `resizeClipStart(clip, amount)` | Move a clip's left edge |
| `resizeClipEnd(clip, amount)` | Move a clip's right edge |

Tracks only enforce their own [placement rules](AudioTrack.md#placement-rules). Overlaps between clips are resolved by the [engine](AudioEngine.md#overwrite) after each edit.

## Buffer and mixing

Each track has its own `std::vector<SampleFrame>` buffer that it renders into:

- **`prepareBuffer(maxFrameCount)`:** sizes the buffer. The engine calls it with the configured buffer size when it creates the track, so the audio thread never allocates.
- **`render(playhead, frameCount)`:** pure virtual. It fills the buffer with this block's audio. See [AudioTrack](AudioTrack.md#rendering).
- **`mixInto(buffer)`:** adds the track's buffer into a destination [`SampleBuffer`](Samples.md#samplebuffer), unless the track is muted.

The engine calls `render` then `mixInto` for every track, every block (see [AudioEngine: Rendering](AudioEngine.md#rendering)). Mute is applied in `mixInto`, so a muted track still renders and simply isn't added.

## See also

- [AudioTrack](AudioTrack.md): the audio implementation
- [Clip](Clip.md): what tracks hold
