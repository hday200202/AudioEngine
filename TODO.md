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

- [ ] `stop()` writes the playhead from the main thread; a stop that lands mid-callback gets overwritten. Use a seek request the audio thread applies
- [ ] `configureDevice()` result is ignored; the destructor uninitialises a device that may never have been initialised
- [ ] Start the device last in the constructor, after the master track exists
- [ ] Track and clip lists aren't protected from the audio thread; edits during playback are a data race
- [ ] Master track does nothing yet (its buffer is never rendered into)
- [ ] Solo flag exists on tracks but the engine doesn't apply it

## Later

- [ ] MIDI clips and tracks (the track owns the instrument)
- [ ] Effects on tracks and the master
- [ ] Automation envelopes per track
- [ ] Short fade on play/pause to avoid clicks
- [ ] Update stale comments (`ClipSamples`, `SampleBuffer`, `fetchSamples`, `AudioSource` constructor)
