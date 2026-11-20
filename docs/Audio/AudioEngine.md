# AudioEngine

Source: [AudioEngine.hpp](../../src/Audio/AudioEngine.hpp) · [AudioEngine.cpp](../../src/Audio/AudioEngine.cpp) · Up: [Documentation index](../README.md)

The engine is the whole public interface. It:

- owns every [track](Track.md), [clip](Clip.md) and [audio source](AudioSource.md), handing out IDs instead of pointers;
- applies every edit, including the [overwrite](#overwrite) rules when clips overlap;
- runs the miniaudio playback device and renders audio on its callback.

Nothing outside the engine should hold a `Track*`, `Clip*` or `AudioSource*`.

## Configuration

```cpp
AudioEngine engine(AEConfig{ SampleRate::SR48000, 512 });
```

| `AEConfig` field | Default | Meaning |
|---|---|---|
| `sampleRate` | `SR48000` | Device and [source decoding](AudioSource.md#decoding) rate. `SR44100`, `SR48000` or `SR96000` |
| `bufferSize` | `512` | Frames per audio callback; also the size of every [track buffer](Track.md#buffer-and-mixing) |

The constructor calls `init(cfg)`, which:
1. stores the config;
2. sets the shared source sample rate;
3. creates the master track and sizes its buffer;
4. starts the device last.

Initialisation failures are printed to `stderr`. `init` returns `false` if the device can't be configured or started.

The engine can't be copied or moved, because miniaudio holds a pointer to it.

## Playback

| Method | Effect |
|---|---|
| `play()` | Start advancing the playhead and rendering |
| `pause()` | Stop rendering; the playhead stays where it is |
| `stop()` | Stop rendering and move the playhead to the virtual cursor |
| `setVirtualCursor(position)` | Set where `stop()` returns the playhead to |

The device keeps running the whole time. While paused, `process()` returns early, and miniaudio outputs the silence it pre-zeroed. `stop()` doesn't move the playhead itself: it sets a flag, and the audio thread performs the seek at the start of its next block. That way only the audio thread ever writes the playhead.

## IDs and slot tables

`TrackID`, `ClipID` and `AudioSourceID` all have the same shape:

```cpp
struct { uint32_t index = UINT32_MAX; uint32_t generation = 0; };
```

A default-constructed ID (`{}`) is invalid. Each kind of object lives in a slot table: a `std::vector` of `{ID, pointer}` entries plus a deque of free indices.

- **Adding** takes a free slot if there is one and increments its generation, or else appends a new slot with generation 0.
- **Removing** deletes the object, nulls the pointer and returns the index to the free list.
- **Looking up** (`findTrack`, `findClip`) succeeds only if the index is in range and the generation matches. A stale ID fails the lookup instead of reaching whatever reused the slot.

Free indices are returned to the front of the deque and taken from the back, so the oldest free slot is reused first. That delays reuse and makes it even less likely that an old ID could match.

### ClipEntry

Clip slots carry extra bookkeeping, so the clip table is a vector of `ClipEntry`:

| Field | Meaning |
|---|---|
| `id` | The slot's current `ClipID` |
| `track` | The track the clip is on |
| `source` | The source it plays (`{}` for non-audio clips) |
| `clip` | The clip itself; `nullptr` while the slot is free |

Storing `track` and `source` here gives `getClipTrack`, `getClipSource` and the overwrite logic a single lookup, with no pointer scans. Each clip also knows its own ID ([`Clip::getID`](Clip.md#identity)), which is how the engine turns the `Clip*` results of [track queries](AudioTrack.md#queries) back into IDs.

## Threading

| Thread | Calls |
|---|---|
| Main thread | Every public method |
| Audio thread (miniaudio) | `dataCallback` → `process()` only |

The public API is designed for a single main thread. Two threads calling the engine at once isn't supported.

**Parameters** (gain, pan, mute, solo on [tracks](Track.md#mixer-parameters) and [clips](Clip.md#gain-and-pan)) are `std::atomic`. Their setters and getters never lock.

**Structural edits** lock `m_mutex` with `std::lock_guard`. At the top of `process()`, the audio thread spins on `try_lock` for up to 500 µs (`LOCK_WAIT`). Edits hold the lock for microseconds, so the audio thread almost always gets it well within that time. It never sleeps or blocks, and 500 µs is a small fraction of a 10.7 ms block.

If the deadline passes (for example, the OS paused the main thread while it held the lock), the whole block is skipped: no seek, no render, no playhead advance, and that block plays silence. Before the bounded wait, the beat demo skipped about 4 blocks per run at roughly 250 edits a second; with it, none were audible.

**Reads** of structure (positions, queries) don't lock. The main thread is the only writer, so its own reads can't race.

**Locking rule:** public methods lock and then call private functions; private functions never lock. Internal code that removes a clip calls `removeClipImpl`, never the public `removeClip`, because `std::mutex` deadlocks if a thread locks it twice.

| Locks | Doesn't lock |
|---|---|
| `addTrack`, `removeTrack` | `loadAudioSource` (the audio thread never reads the source table, and decoding is slow) |
| `addAudioClip`, `removeClip` | `unloadAudioSource` (only deletes sources no clip uses) |
| `moveClip`, `resizeClipStart`, `resizeClipEnd`, `moveClipToTrack` | All parameter setters/getters and all queries |

## API

### Sources

| Method | Returns | Notes |
|---|---|---|
| `loadAudioSource(path)` | `AudioSourceID` | `{}` if the file doesn't exist or can't be decoded |
| `unloadAudioSource(id)` | | Does nothing if any clip still uses the source |

### Tracks

| Method | Returns | Notes |
|---|---|---|
| `addTrack(type)` | `TrackID` | Only `MediaType::AUDIO` for now; `MIDI` returns `{}` |
| `removeTrack(id)` | | Also removes every clip on the track |
| `getTracks()` | `std::vector<TrackID>` | Live tracks in slot order |
| `setTrackGain/Pan/Mute/Solo(id, value)` | `bool` | `false` for a stale ID. Values are [clamped](Track.md#mixer-parameters) |
| `setTrackName(id, name)` | `bool` | `false` for a stale ID or an empty name |
| `getTrackGain/Pan`, `isTrackMuted/Soloed`, `getTrackName` | value | [Invalid values](#invalid-values) for a stale ID |

### Clips

| Method | Returns | Notes |
|---|---|---|
| `addAudioClip(track, source, start, offset, end)` | `ClipID` | `{}` on failure. `end = 0` plays to the end of the source. [Overwrites](#overwrite) overlaps |
| `removeClip(id)` | | |
| `moveClip(id, amount)` | | Shifts the clip by `amount` frames; negative moves left |
| `resizeClipStart(id, amount)` | | Moves the left edge; offset follows. Positive trims |
| `resizeClipEnd(id, amount)` | | Moves the right edge. Negative trims |
| `moveClipToTrack(id, track)` | | Same position on another track of the same type |
| `setClipGain/Pan(id, value)` | `bool` | `false` for a stale ID. Values are [clamped](Clip.md#gain-and-pan) |
| `getClipGain/Pan` | `float` | [Invalid values](#invalid-values) for a stale ID |
| `getClipStart/End/Offset(id)` | `uint64_t` | `INVALID_POSITION` for a stale ID |
| `getClipTrack(id)`, `getClipSource(id)` | ID | `{}` for a stale ID |
| `getClipAt(track, position)` | `ClipID` | `{}` if no clip covers `position` |
| `getClipsInRange(track, start, end)` | `std::vector<ClipID>` | Clips overlapping `[start, end)` |

Moves and resizes go through the [track's placement rules](AudioTrack.md#placement-rules). If a rule rejects the edit, nothing changes; otherwise the engine runs the overwrite.

### Invalid values

Getters return a plain value. For a stale ID, it's one the matching setter could never produce:

| Constant | Value | Used by |
|---|---|---|
| `INVALID_GAIN` | `-1.f` | Track and clip gain (valid range `[0, 2]`) |
| `INVALID_PAN` | `-2.f` | Track and clip pan (valid range `[-1, 1]`) |
| `INVALID_POSITION` | `UINT64_MAX` | Clip start, end and offset |
| `{}` | index `UINT32_MAX` | IDs returned by getters and queries |

Booleans have no spare value, so `isTrackMuted` and `isTrackSoloed` return `false` for a stale ID. `getTrackName` returns `""`, which a live track can't have, because empty names are rejected.

## Overwrite

Clips on a track never overlap. After a clip is added, moved, resized or moved to another track, `overwriteIfOverlap` resolves every clip on the same track that overlaps it. Two clips overlap when `a.start < b.end && a.end > b.start`.

For each overlapping clip, with the edited clip as `new`:

| Case | Condition | Result |
|---|---|---|
| Covered | other lies entirely inside `new` | Other is removed |
| Tail | other starts before `new` and ends inside it | Other's end is trimmed to `new.start` |
| Head | other starts inside `new` and ends after it | Other's start is trimmed to `new.end`; its offset moves with it |
| Split | other starts before and ends after `new` | Other becomes the left piece (ends at `new.start`). A new clip is created for the right piece (starts at `new.end`, same source, offset shifted, gain and pan copied) |

The trims use the track's own resize methods, so offsets stay correct. The split's right piece is created with `createAudioClip`, so it gets its own ID and `ClipEntry`.

Overwrites only change clips. They're never reverted, for example when a clip is moved away again, which matches Ableton.

## Rendering

`process(output, frameCount)` runs on the audio thread for every block:

1. Take the lock, retrying for up to 500 µs; if it's still held, return (silent block).
2. If `stop()` requested a seek, move the playhead to the virtual cursor.
3. If paused, return.
4. For each live track: [`render`](AudioTrack.md#rendering) its clips into its buffer, then [`mixInto`](Track.md#buffer-and-mixing) the output.
5. Mix the master track into the output.
6. Advance the playhead by `frameCount`.

The output buffer is miniaudio's own, already zeroed, and its stereo `float` layout matches [`SampleFrame`](Samples.md#sampleframe), so it's cast directly.

## Destruction

The destructor uninitialises the device first, which waits for any running callback to finish. Then it deletes the tracks, the master track, the clips and the sources, so nothing can be rendering while things are deleted. Tracks don't delete their clips; the engine does.

## Known gaps

- **`LOCK_WAIT`:** defined as 500, but `process()` still uses a hard-coded `microseconds(500)`.

- **Master track:** not wired up. Nothing renders into it, so mixing it adds silence. Tracks mix directly into the output.
- **Solo:** stored on tracks, but `process()` doesn't apply it.
- **Destructor:** calls `ma_device_uninit` even if device init failed. `m_deviceInitialized` is declared but not used yet.
- **`unloadAudioSource`:** refuses silently while a clip uses the source; it doesn't return a result.
- **`INVALID_ID`:** the macro has a trailing semicolon and is unused.

See [TODO.md](../../TODO.md) for the full list.
