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
- [ ] Apply solo: if any track is soloed, mix only soloed tracks
- [ ] Ramp gain/pan/mute changes across a block instead of jumping (the only clicks left in the beat demo are its mute toggles)
- [ ] Short fade on play/pause to avoid clicks (same ramp mechanism)

## Fades

- [ ] Fade setters (clamped ≥ 0) through the engine, and public getters on `Clip`
- [ ] Curve types (linear now; equal-power, exponential, S-curve)
- [ ] Pass the sample rate to tracks with the buffer size (`prepare(maxFrames, sampleRate)`) instead of reading `AudioSource::getSampleRate()` in `render`

## Later

- [ ] Default track names when none is given: the audio source's name, or "Audio/MIDI Track #" (decide where the number comes from)
- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
