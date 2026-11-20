# AudioSource

Source: [AudioSource.hpp](../../src/Audio/AudioSource.hpp) · [AudioSource.cpp](../../src/Audio/AudioSource.cpp) · Up: [Documentation index](../README.md)

Decoded audio held in memory as a `std::vector<SampleFrame>`. [AudioClips](AudioClip.md) point into it, and many clips can share one source.

Sources are loaded, owned and deleted by the [engine](AudioEngine.md#sources) and addressed by `AudioSourceID`. They can't be copied or moved, because clips hold pointers to them.

## AudioSourceID

```cpp
struct AudioSourceID { uint32_t index = UINT32_MAX; uint32_t generation = 0; };
```

See [AudioEngine: IDs and slot tables](AudioEngine.md#ids-and-slot-tables).

## Decoding

`AudioSource(filePath)` decodes the whole file with miniaudio's `ma_decode_file`, converting to:

- 32-bit float,
- 2 channels (mono files are upmixed),
- the engine's sample rate (files at other rates are resampled).

The result is stored as [`SampleFrame`](Samples.md#sampleframe)s. Every source then matches the output device, and rendering never converts anything.

The sample rate is a `static` shared by all sources. The engine sets it (through `setSampleRate`, as a friend) in `init`, before any source is loaded. `getSampleRate()` and `getChannels()` report the format.

If decoding fails, the constructor prints an error and the source stays empty with `isLoaded() == false`. The engine checks this and returns an invalid ID instead of keeping the source.

## Data access

| Method | Returns |
|---|---|
| `getData(offset = 0)` | Pointer to the frame at `offset`, or `nullptr` if `offset >= getSize()` |
| `getSize()` | Total frames |
| `isLoaded()` | Whether the source holds audio |
| `setData(data, size)` | Replace the contents from memory (`size` in frames) and mark the source loaded |

The data never changes after loading while clips use it. [Unloading](AudioEngine.md#sources) is refused while any clip still refers to the source, so the audio thread can read it without locking.

## See also

- [AudioClip](AudioClip.md): plays a window of a source
- [Samples](Samples.md): the frame format
