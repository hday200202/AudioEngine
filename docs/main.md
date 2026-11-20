# main.cpp

Source: [src/main.cpp](../src/main.cpp) · Up: [Documentation index](README.md)

The test program. It runs a suite of checks against the [AudioEngine](Audio/AudioEngine.md) public API. If every check passes, it runs the [beat demo](Demo/BeatDemo.md).

```sh
./build.sh && ./bin/AudioEngine.exe
```

Run it from the project root: the tests load `sword.wav` and `CMakeLists.txt` by relative path. The exit code is `1` if any check fails, and the demo is skipped.

## Structure

Each section is a function that creates its own tracks and removes them at the end. That keeps sections independent, and the engine is empty when the demo starts. Small helpers keep the checks to one line each:

| Helper | Purpose |
|---|---|
| `check(passed, description)` | Prints PASS/FAIL and counts failures |
| `same(a, b)` | Compares two IDs (index and generation) |
| `valid(id)` | `true` unless the index is `UINT32_MAX` |
| `placed(engine, clip, start, end, offset)` | Checks all three clip positions at once |
| `contains(ids, id)` | Searches a vector of IDs returned by a query |

## Sections

| Section | Covers |
|---|---|
| Track IDs | Slot reuse and generations, stale/repeated removals, MIDI rejected, `getTracks` |
| Audio sources | Missing and undecodable files, unloading refused while in use and allowed after |
| Clip IDs and getters | Stale clip IDs, stored positions, `end = 0` default, invalid track/source, removing a track removes its clips |
| Stale IDs | Every setter returns `false` and every getter returns its [invalid value](Audio/AudioEngine.md#invalid-values) |
| Parameters | Defaults, set/get round trips, clamping, empty name rejected |
| Overwrite on add | All [overwrite cases](Audio/AudioEngine.md#overwrite): tail trim, head trim, full cover, exact replace, split |
| Position queries | `getClipAt` and `getClipsInRange` edges (end is exclusive, touching clips excluded) |
| Move and resize | Every [bounds rule](Audio/AudioTrack.md#placement-rules) in `AudioTrack` |
| Move and resize overwrite | Moves and resizes trimming or splitting neighbours |
| Move clip to track | Stored track updated, overwrite on the new track, invalid and same-track moves |
| Edits during playback | 5000 rounds of edits on a muted track while the audio thread runs |

## Notes

- The two error lines in the output ("Path does not exist", "Could not decode file") are expected. They come from the bad-file tests.
- The clip free list is first-in, first-out (see [IDs and slot tables](Audio/AudioEngine.md#ids-and-slot-tables)), so a new clip doesn't necessarily reuse the slot that was just freed. The tests check that removed IDs go stale, not which slot is reused.
- The playback stress test shows the [locking](Audio/AudioEngine.md#threading) holds up under constant edits. A data race can stay hidden on any one run, though, so treat it as a smoke test rather than proof.
