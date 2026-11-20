# Miniaudio

Source: [Miniaudio.cpp](../../src/Audio/Miniaudio.cpp) · Up: [Documentation index](../README.md)

miniaudio is a single-header library. Every file can include `<miniaudio.h>` for the declarations, but exactly one file must define `MINIAUDIO_IMPLEMENTATION` before including it, so the implementation gets compiled once. This file is that one file and contains nothing else.

Don't define `MINIAUDIO_IMPLEMENTATION` anywhere else, or the link fails with duplicate symbols.

The header lives under `ext/`, which [CMakeLists.txt](../../CMakeLists.txt) adds to the include path. On Linux and other Unix systems, CMake also links the libraries miniaudio needs (`Threads`, `dl`, `m`).

## Where miniaudio is used

| Where | What |
|---|---|
| [AudioEngine](AudioEngine.md#configuration) | `ma_device` playback device: config, init, start, data callback, uninit |
| [AudioEngine](AudioEngine.md#configuration) | `ma_standard_sample_rate_*` values behind the `SampleRate` enum |
| [AudioSource](AudioSource.md#decoding) | `ma_decode_file` to load and convert files, `ma_free` to release the decoded buffer |
