# TODO

Current state: a file plays end to end (AudioSource -> AudioClip -> AudioTrack -> AudioEngine -> miniaudio).
Tracks, clips and sources are addressed by `{index, generation}` IDs, and overlapping clips overwrite (trim, delete or split).

## Done

- [x] `TrackID`, `ClipID`, `AudioSourceID` as `{index, generation}` slot IDs; slots are reused and stale IDs are rejected
- [x] Engine owns tracks, clips and sources; tracks only hold `AudioClip*`
- [x] `addTrack` / `removeTrack`, `addAudioClip` / `removeClip`, `loadAudioSource` / `unloadAudioSource` take and return IDs
- [x] Engine-level overwrite on add (`overwriteIfOverlap`)
- [x] Seek request: `stop()` sets `m_pendingSeek`, the audio thread moves the playhead to the virtual cursor
- [x] `init()` returns false on failure; device is configured and started last, after the master track exists

## Threading (replaces the edit queue)

- [x] Remove the edit queue: `Edits.hpp` / `Edits.cpp`, `submitEdit`, `applyEdits`, the ring buffer
- [x] Make track and clip gain/pan/mute/solo `std::atomic`, set and read directly from any thread
- [x] Add a `std::mutex` to the engine; structural methods lock it, and internal callers use `removeClipImpl` so nothing locks twice
- [x] `process()` uses `try_to_lock`; if the lock is taken, return (silent block) and don't advance the playhead
- [x] Engine methods taking IDs for move, move to track, resize start/end, and parameter setters/getters
- [x] Getters return invalid values for stale IDs (`INVALID_GAIN`, `INVALID_PAN`, `INVALID_POSITION`, `{}`); mute/solo return false
- [x] `ClipEntry` table stores each clip's track and source IDs; `Clip::getID()` maps track results back to IDs
- [ ] Later, if skipped blocks are audible: replace the mutex with a swap of a read-only render list (public API unchanged)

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

## Mixing

- [ ] Master routing: render each track into its own buffer, sum into the master's buffer, apply the master's gain/pan (and later effects), then write to the output. The master has no clips; processing must not clear the mixed audio
- [ ] Apply solo: if any track is soloed, mix only soloed tracks

## Later

- [ ] Default track names when none is given: the audio source's name, or "Audio/MIDI Track #" (decide where the number comes from)
- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
- [ ] Short fade on play/pause to avoid clicks
- [ ] Update stale comments (`ClipSamples`, `SampleBuffer`, `fetchSamples`, `AudioSource` constructor)
