# AudioTrack

Source: [AudioTrack.hpp](../../src/Audio/AudioTrack.hpp) · [AudioTrack.cpp](../../src/Audio/AudioTrack.cpp) · Up: [Documentation index](../README.md) · Base: [Track](Track.md)

A [Track](Track.md) that holds [AudioClips](AudioClip.md) and renders them. It's also used for the engine's master track.

The track stores `std::vector<AudioClip*>`. It doesn't own the clips: the [engine](AudioEngine.md) creates and deletes them. `AudioTrack` is a friend of `AudioClip`, so it's the only class besides the clip itself that can change a clip's start, end and offset.

## Adding and removing

- **`addClip(clip)`:** rejects anything that isn't an audio clip, and any clip already on this track. It doesn't check for overlaps; the engine [overwrites](AudioEngine.md#overwrite) afterwards.
- **`removeClip(clip)`:** detaches the pointer. The clip itself is untouched.

## Queries

| Method | Matches |
|---|---|
| `getClipAt(position)` | The clip with `start <= position < end` |
| `getClipsInRange(start, end)` | Every clip overlapping `[start, end)`. Clips that only touch an edge are excluded |

Both return `Clip*`. The engine converts them to IDs with [`Clip::getID`](Clip.md#identity).

## Placement rules

Every move or resize first checks that the clip is on this track, and returns `false` without changing anything if a rule fails. Amounts are signed frame counts. Negative amounts are converted to a distance without overflowing, even for `INT64_MIN`.

| Method | Effect | Rejected when |
|---|---|---|
| `moveClip(clip, offset)` | `start` and `end` shift by `offset`; length and source offset unchanged | The new start would be before `0` |
| `resizeClipStart(clip, amount)` | `start` moves by `amount`; `end` stays; source `offset` moves by the same amount | Positive: `amount >= length` (would leave no length). Negative: the distance is past `start` (before `0`) or past `offset` (before the source's first frame) |
| `resizeClipEnd(clip, amount)` | `end` moves by `amount` | Negative: the distance is `>= length` |

Extending `end` has no upper limit. A clip can run past the end of its source, and the extra part is silent (see [AudioClip](AudioClip.md#the-window-model)).

`resizeClipStartTo` (private) is the shared helper that moves `start` while keeping `end` fixed and shifting `offset`. The engine's head trim and split also go through `resizeClipStart`, so offsets always stay consistent.

## Rendering

`render(playhead, frameCount)` runs on the audio thread:

1. Zero the first `frameCount` frames of the track buffer.
2. For each clip, call [`fetchSamples(playhead, frameCount)`](AudioClip.md#fetching-samples). Skip the clip if it has nothing in this block.
3. Work out the combined gain and pan for the clip, then add its samples into the buffer at `bufferOffset`.

Gain is `clip gain × track gain`. Pan is a balance control applied for the clip and the track in turn: panning right only turns the left channel down, and panning left only turns the right down.

```
left  = gain × (1 − max(0, clipPan)) × (1 − max(0, trackPan))
right = gain × (1 + min(0, clipPan)) × (1 + min(0, trackPan))
```

At centre both factors are 1. At full right the left channel is silent and the right is untouched.

### Fades

Each clip fades in over its first `m_fadeInMS` and out over its last `m_fadeOutMS` (4 ms by default, 192 frames at 48 kHz), so clips that start or stop mid-waveform don't click. Per clip per block:

1. Convert the fade times to frames, and cap each at half the clip's length so the two fit.
2. For each frame, work out its timeline position `p = playhead + bufferOffset + i`.
3. Multiply in `(p - start) / fadeIn` inside the fade-in and `(end - p) / fadeOut` inside the fade-out (linear for now).

The gain depends only on `p`, so a fade spanning several blocks needs no stored state, and seeking into the middle of a fade gives the right gain immediately. Rendering in one block or many gives identical output.

Clips are added rather than copied into the buffer. Clips on one track never overlap, so in practice at most one clip writes each frame.

After `render`, the engine calls [`mixInto`](Track.md#buffer-and-mixing) to add the buffer to the output.

## See also

- [Track](Track.md): base class, parameters and mixing
- [AudioClip](AudioClip.md): what this track holds
- [AudioEngine: Overwrite](AudioEngine.md#overwrite): how overlaps are resolved after these methods run
