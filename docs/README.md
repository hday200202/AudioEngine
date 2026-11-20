# AudioEngine documentation

A DAW-style audio engine in C++ built on [miniaudio](https://miniaud.io). It plays audio clips placed on tracks along a timeline, Ableton-style: clips on a track never overlap, and placing one clip over another overwrites it.

The docs mirror [`src/`](../src). Each page covers one source file (or a header/source pair) and links to it.

| Doc | Source | What it is |
|---|---|---|
| [main.md](main.md) | [main.cpp](../src/main.cpp) | Test suite, then the beat demo |
| [Demo/BeatDemo.md](Demo/BeatDemo.md) | [BeatDemo.hpp](../src/Demo/BeatDemo.hpp) / [.cpp](../src/Demo/BeatDemo.cpp) | Synthesized 16-bar beat played under live edits |
| [Audio/AudioEngine.md](Audio/AudioEngine.md) | [AudioEngine.hpp](../src/Audio/AudioEngine.hpp) / [.cpp](../src/Audio/AudioEngine.cpp) | The public API: owns everything, drives miniaudio |
| [Audio/Track.md](Audio/Track.md) | [Track.hpp](../src/Audio/Track.hpp) / [.cpp](../src/Audio/Track.cpp) | Abstract track: mixer parameters, buffer, clip interface |
| [Audio/AudioTrack.md](Audio/AudioTrack.md) | [AudioTrack.hpp](../src/Audio/AudioTrack.hpp) / [.cpp](../src/Audio/AudioTrack.cpp) | Track of audio clips: placement rules and rendering |
| [Audio/Clip.md](Audio/Clip.md) | [Clip.hpp](../src/Audio/Clip.hpp) / [.cpp](../src/Audio/Clip.cpp) | Abstract clip: timeline position, gain, pan, ID |
| [Audio/AudioClip.md](Audio/AudioClip.md) | [AudioClip.hpp](../src/Audio/AudioClip.hpp) / [.cpp](../src/Audio/AudioClip.cpp) | A window into an audio source |
| [Audio/AudioSource.md](Audio/AudioSource.md) | [AudioSource.hpp](../src/Audio/AudioSource.hpp) / [.cpp](../src/Audio/AudioSource.cpp) | Decoded audio data in memory |
| [Audio/Samples.md](Audio/Samples.md) | [Samples.hpp](../src/Audio/Samples.hpp) | Sample frame and buffer structs |
| [Audio/Miniaudio.md](Audio/Miniaudio.md) | [Miniaudio.cpp](../src/Audio/Miniaudio.cpp) | The miniaudio implementation unit |

Open work is tracked in [TODO.md](../TODO.md).

## Building

```sh
./build.sh [debug | release | rdbi]    # default: debug
```

[build.sh](../build.sh) configures CMake ([CMakeLists.txt](../CMakeLists.txt)) into `build/<mode>/` and puts the executable in `bin/`. It uses Ninja when available and keeps compiler colours when run in a terminal. Run `./bin/AudioEngine.exe` from the project root, since the tests load `sword.wav` by relative path.

CMake compiles every `.cpp` under `src/` and adds every header directory under `src/` and `ext/` to the include path, so new files need no CMake changes. The standard is C++26.

## How it fits together

```
AudioEngine ──owns──> Track*        (by TrackID)     ──holds──> AudioClip* (not owned)
            ──owns──> Clip*         (by ClipID)
            ──owns──> AudioSource*  (by AudioSourceID) <──points to── AudioClip
            ──drives─> ma_device ──callback──> process() ──> Track::render / mixInto
```

- The [engine](Audio/AudioEngine.md) owns every track, clip and source, and is the only public way to change them. Callers hold IDs, never pointers.
- A [track](Audio/Track.md) holds pointers to the clips placed on it, but doesn't own or delete them.
- A [clip](Audio/AudioClip.md) points at an [audio source](Audio/AudioSource.md) and describes which part of it plays where on the timeline.
- miniaudio calls the engine's `process()` on its own audio thread. Each track [renders](Audio/AudioTrack.md#rendering) its clips into its own buffer, then [mixes](Audio/Track.md#buffer-and-mixing) that buffer into the output.

## Core concepts

### Frames, not samples

Every position and length (playhead, clip start/end/offset, buffer size) is measured in **frames**. A frame is one [`SampleFrame`](Audio/Samples.md#sampleframe): one left and one right `float`. All audio is stereo 32-bit float at the engine's sample rate, and [sources are converted](Audio/AudioSource.md#decoding) to that format when they're loaded.

### The timeline model

A clip has three positions:

- `start`: where the clip begins on the timeline.
- `end`: where it stops on the timeline (exclusive).
- `offset`: where in its source the clip begins reading.

So the clip plays source frames `offset ...` at timeline frames `start ... end`. Trimming the left edge moves `start` and `offset` together, so the audio stays in place on the timeline. See [AudioClip](Audio/AudioClip.md#the-window-model).

### IDs

Tracks, clips and sources are addressed by `{index, generation}` IDs. When something is removed, its slot's generation goes up when the slot is next reused, so any ID still pointing at the old object stops working instead of silently pointing at the new one. See [AudioEngine: IDs and slot tables](Audio/AudioEngine.md#ids-and-slot-tables).

### Threading

There are two threads: the main thread, which calls the engine API, and miniaudio's audio thread, which calls `process()`.

- **Parameters** (gain, pan, mute, solo) are `std::atomic` and can be set and read at any time.
- **Structural edits** (adding, removing, moving or resizing tracks and clips) take the engine's mutex. The audio thread retries `try_lock` for at most 500 µs, which is far longer than an edit takes, and never blocks. Only if that deadline passes is the block skipped (silence).

See [AudioEngine: Threading](Audio/AudioEngine.md#threading).
