# Clip

Source: [Clip.hpp](../../src/Audio/Clip.hpp) · [Clip.cpp](../../src/Audio/Clip.cpp) · Up: [Documentation index](../README.md)

The abstract base for every clip: a region of the timeline with a gain and pan. [AudioClip](AudioClip.md) is the only implementation so far; MIDI clips are planned.

Clips are created, owned and deleted by the [engine](AudioEngine.md#clips) and placed on a [track](Track.md#clip-interface).

## ClipID and MediaType

```cpp
struct ClipID { uint32_t index = UINT32_MAX; uint32_t generation = 0; };
enum class MediaType { AUDIO, MIDI };
```

`ClipID` works like every engine ID (see [IDs and slot tables](AudioEngine.md#ids-and-slot-tables)).

`MediaType` is shared by clips and tracks. A clip can only go on a track of the same type, so the check is just `track->getType() == clip->getType()`.

## Identity

`getID()` returns the clip's `ClipID`. The engine sets it once, when it creates the clip, through the private `setID` (`AudioEngine` is a friend). It never changes afterwards: a reused slot gets a brand-new clip object with a new generation.

This lets the engine turn the `Clip*` results of [track queries](AudioTrack.md#queries) back into IDs without searching.

## Position

| Field | Meaning |
|---|---|
| `m_start` | Where the clip begins on the timeline (frames) |
| `m_end` | Where it stops on the timeline (exclusive) |
| `m_offset` | Where in its source the clip begins reading |

The getters are public. The setters are protected, so only the clip type itself and its track (through friendship) can change them. The engine never sets positions directly; it goes through the [track's placement rules](AudioTrack.md#placement-rules).

- `setStart(start)` moves the whole clip: `end` shifts by the same amount, so the length is kept. Unsigned wrap-around makes the shift correct in both directions.
- `setEnd(end)` moves only the right edge.
- `setOffset(offset)` is pure virtual. It's left to each clip type, since the offset's meaning depends on the source.

Positions are plain `uint64_t`, not atomic. They only change during structural edits, which hold the [engine lock](AudioEngine.md#threading).

## Gain and pan

| Parameter | Default | Range |
|---|---|---|
| Gain | `1.0` | `[0, 2]`, clamped |
| Pan | `0.0` (centre) | `[-1, 1]`, clamped |

Both are `std::atomic<float>` and can be changed during playback. How they're applied is described in [AudioTrack: Rendering](AudioTrack.md#rendering).

## Fades

| Field | Default | Meaning |
|---|---|---|
| `m_fadeInMS` | `4.0` | Fade-in length at the clip's start, in milliseconds |
| `m_fadeOutMS` | `4.0` | Fade-out length at the clip's end, in milliseconds |

Both are atomic. They're applied in [AudioTrack: Fades](AudioTrack.md#fades). There are no setters or curve types yet (see [TODO.md](../../TODO.md)).

## See also

- [AudioClip](AudioClip.md): the audio implementation
- [Track](Track.md): what clips are placed on
