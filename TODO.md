# TODO

Current state: an arrangement of clips on tracks plays end to end (AudioSource -> AudioClip -> AudioTrack -> AudioEngine -> miniaudio), with click-free clip edges and edits safe during playback.
Tracks, clips and sources are addressed by `{index, generation}` IDs, and overlapping clips overwrite (trim, delete or split).
Docs are in [docs/](docs/README.md); `main.cpp` runs 97 checks, then the beat demo.

## Done

- [x] `TrackID`, `ClipID`, `AudioSourceID` as `{index, generation}` slot IDs; slots are reused and stale IDs are rejected
- [x] Engine owns tracks, clips and sources; tracks only hold `AudioClip*`
- [x] `addTrack` / `removeTrack`, `addAudioClip` / `removeClip`, `loadAudioSource` / `unloadAudioSource` take and return IDs
- [x] Engine-level overwrite on add, move, resize and move to track (`overwriteIfOverlap`)
- [x] Seek request: `stop()` sets `m_pendingSeek`, the audio thread moves the playhead to the virtual cursor
- [x] `init()` returns false on failure; device is configured and started last, after the master track exists
- [x] Clip edge fades (4 ms default) in `AudioTrack::render`; position-based, so they work across block boundaries
- [x] Comments updated across the codebase

## Threading

- [x] Removed the edit queue: parameters are `std::atomic`, structural edits lock `m_mutex`, internal callers use `removeClipImpl` so nothing locks twice
- [x] Engine methods taking IDs for move, move to track, resize start/end, and parameter setters/getters
- [x] Getters return invalid values for stale IDs (`INVALID_GAIN`, `INVALID_PAN`, `INVALID_POSITION`, `{}`); mute/solo return false
- [x] `ClipEntry` table stores each clip's track and source IDs; `Clip::getID()` maps track results back to IDs
- [x] `process()` spins on `try_lock` for up to 500 µs before skipping a block; the beat demo went from ~4 skipped blocks per run to none audible
- [ ] Use the `LOCK_WAIT` define in `process()` (it still hard-codes `microseconds(500)`)
- [ ] If skipped blocks ever come back (heavier edits, effects): replace the mutex with a swap of a read-only render list (public API unchanged)

## Track order

- [ ] Keep display order separate from slot indices (e.g. `std::vector<TrackID> m_trackOrder`); position = index in that list
- [ ] `addTrack` appends, `removeTrack` erases, a new `moveTrack` reorders it (IDs never change)
- [ ] `getTracks()` returns tracks in display order

## Edit log (later)

- [ ] Engine records one entry per public call, including every clip it trimmed, deleted or split (one entry = one undo step)
- [ ] Undo/redo from the log
- [ ] Decide how undo restores deleted clips: same slot and ID from a snapshot, or new IDs remapped in the history

## Engine fixes

- [x] `loadAudioSource` returns a valid ID for a file that fails to decode: check `isLoaded()`, delete it and return `{}`
- [ ] Destructor calls `ma_device_uninit` even if device init failed (`m_deviceInitialized` exists but isn't set or checked yet)
- [ ] `unloadAudioSource` refuses silently when a clip still uses the source; return a bool
- [ ] Replace `#define INVALID_ID UINT32_MAX;` (trailing semicolon, unused) with a `constexpr`
- [ ] `Clip` has `friend class Track`, but friendship isn't inherited, so it doesn't give `AudioTrack` access; remove it or add public fade getters

## Mixing

- [ ] Master routing: render each track into its own buffer, sum into the master's buffer, apply the master's gain/pan (and later effects), then write to the output. The master has no clips; processing must not clear the mixed audio
- [ ] Parameter smoothing for track gain/pan/mute/solo (the only clicks left in the beat demo are its mute toggles):
  - [ ] Smoother struct in `Math.hpp` (audio thread only): `current`, `target`, `step`, `remaining`; `setTarget(t, rampFrames)` and `next()`. Fixed-length linear ramp (~10 ms), so it spans blocks and doesn't depend on buffer size
  - [ ] Fold everything into two values per track: `audible = !muted && (!anySoloed || soloed)`, `targetL = gain × audible × (1 − max(0, pan))`, `targetR = gain × audible × (1 + min(0, pan))`; one smoother each for L and R
  - [ ] Move track gain/pan out of `AudioTrack::render` into `Track::mixInto` (render keeps clip gain/pan/fades), so every track type gets smoothing
  - [ ] `mixInto(buffer, anySoloed)`: read the atomics once per block, `setTarget` when a target changes, multiply each frame by `L.next()` / `R.next()`; drop the `if (isMuted()) return;`
  - [ ] `process()`: work out `anySoloed` once per block and pass it to every `mixInto` (this also implements solo)
  - [ ] Snap the smoothers to their targets when a track is created, so it doesn't fade in from 0
  - [ ] Optional: skip `render`/`mixInto` for a track whose smoothers have settled at 0 (only after the ramp finishes)
- [ ] Same smoother per clip for clip gain/pan, if changing them during playback ever clicks
- [ ] Short fade on play/pause: a smoother on the master output; on pause, keep rendering until it reaches 0, then stop

## Fades

- [ ] Fade setters (clamped ≥ 0) through the engine, and public getters on `Clip`
- [x] S-curve fades (`sCurve` smoothstep in `Math.hpp`)
- [ ] More curve types (linear, equal-power, exponential) selectable per fade
- [ ] Pass the sample rate to tracks with the buffer size (`prepare(maxFrames, sampleRate)`) instead of reading `AudioSource::getSampleRate()` in `render`

## Later

- [ ] Default track names when none is given: the audio source's name, or "Audio/MIDI Track #" (decide where the number comes from)
- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
