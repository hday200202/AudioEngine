# TODO

Current state: a file plays end to end (AudioSource -> AudioClip -> AudioTrack -> AudioEngine -> miniaudio).

## Next: ID-based tracks and clips

Goal: the UI only ever holds IDs, and every edit goes through the engine.

- [ ] Add `TrackID` and `ClipID` types (small structs wrapping a `uint64_t`, so they can't be mixed up)
- [ ] IDs come from an incrementing counter and are never reused
- [ ] Engine keeps an ID -> pointer lookup; tracks still own their clips
- [ ] `addTrack` returns a `TrackID` instead of a `Track*`
- [ ] Engine methods for clips, all taking IDs: add, remove, move, resize start, resize end, set gain, set pan
- [ ] Engine getters for the UI: clip at position, clips in range, clip start/end/offset
- [ ] Tracks report which clips an edit created (split) or deleted (overwrite), so the engine can update its ID table
- [ ] Stop handing out `Track*` / `Clip*` outside the engine

## Engine issues to come back to

- [ ] Finish the pending seek: synchronize `m_pendingSeek` and `m_virtualCursor` across threads, and consume requests without losing a concurrent request
- [ ] `init()` must return false on configuration failure and true on success; track device initialization for lifecycle/error handling
- [ ] Start the device last in the constructor, after the master track exists
- [ ] Implement a thread-safe `pendingEdits` queue alongside the ID-based API. Commands need an operation plus IDs/arguments; apply edits at a safe processing boundary. Include track/clip edits and parameter changes. Avoid allocation/deallocation or blocking work in the audio callback
- [ ] Implement master routing: clear the master's buffer, render each track into its own buffer, sum those buffers into the master's buffer, process the master's effects and gain/pan, then mix its finished buffer into the output. The master has no source clips. Decide later whether it needs its own `render()` override or a separate processing function; processing must not clear the already mixed audio
- [ ] Solo flag exists on tracks but the engine doesn't apply it

## Later

- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
- [ ] Short fade on play/pause to avoid clicks
- [ ] Update stale comments (`ClipSamples`, `SampleBuffer`, `fetchSamples`, `AudioSource` constructor)
