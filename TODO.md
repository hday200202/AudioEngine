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
- [x] Lock-free SPSC edit queue (`submitEdit` / `applyEdits`) with track gain/pan/mute/solo/name and clip gain/pan

## Edit queue

- [ ] Call `applyEdits()` from `process()` (currently nothing applies queued edits)
- [ ] Handle `MoveClip`, `MoveClipToTrack`, `ResizeClipStart`, `ResizeClipEnd` (currently dropped silently)
- [ ] Add `else static_assert(always_false<Command>)` to the visitor so unhandled commands fail to compile
- [ ] Decide where structural edits run. Move/resize can trigger the overwrite, which creates and deletes clips, so it can't run on the audio thread. Option: parameters through the queue, structural edits on the main thread plus an atomic swap of a read-only render list
- [ ] Take `SetTrackName` out of the queue (`std::string` allocates; the audio thread never reads names)
- [ ] Editing while playing races with `process()`; `pause()` doesn't wait for a callback already in progress

## Handles

- [ ] Give the engine a way to hand out `TrackHandle` / `ClipHandle` (constructors are private and nothing creates them)
- [ ] Implement the handle getters (all return 0 right now)

## Engine fixes

- [x] `loadAudioSource` returns a valid ID for a file that fails to decode: check `isLoaded()`, delete it and return `{}`
- [ ] Destructor calls `ma_device_uninit` even if device init failed; track whether the device was initialised
- [ ] `unloadAudioSource` refuses silently when a clip still uses the source; return a bool
- [ ] Replace `#define INVALID_ID UINT32_MAX;` (trailing semicolon, unused) with a `constexpr`

## Mixing

- [ ] Master routing: render each track into its own buffer, sum into the master's buffer, apply the master's gain/pan (and later effects), then write to the output. The master has no clips; processing must not clear the mixed audio
- [ ] Apply solo: if any track is soloed, mix only soloed tracks

## Later

- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
- [ ] Short fade on play/pause to avoid clicks
- [ ] Update stale comments (`ClipSamples`, `SampleBuffer`, `fetchSamples`, `AudioSource` constructor)
