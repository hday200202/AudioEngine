#include "BeatDemo.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include <miniaudio.h>

#include "Audio/AudioEngine.hpp"

namespace fs = std::filesystem;

namespace {

using Clock  = std::chrono::steady_clock;
using Frames = std::vector<SampleFrame>;

constexpr float     TWO_PI  = 6.28318530718f;
constexpr double    BPM     = 120.0;
constexpr int       BARS    = 16;
constexpr int       STEPS   = 16;               // 16th notes per bar


/*
    Timing helpers:
    - Everything is placed on a 16th-note grid at BPM
*/
uint32_t rate()                     { return AudioSource::getSampleRate(); }
uint64_t stepFrames()               { return uint64_t(rate() * 60.0 / BPM / 4.0); }
uint64_t barFrames()                { return stepFrames() * STEPS; }
uint64_t at(int bar, int step)      { return uint64_t(bar) * barFrames() + uint64_t(step) * stepFrames(); }
double   barSeconds()               { return double(barFrames()) / rate(); }
float    midiToHz(int note)         { return 440.f * std::pow(2.f, (note - 69) / 12.f); }


/*
    Noise:
    - Deterministic white noise in [-1, 1], so every run sounds the same
*/
struct Noise {
    uint32_t state;
    explicit Noise(uint32_t seed) : state(seed) {}
    float next() {
        state = state * 1664525u + 1013904223u;
        return float(state >> 8) * (2.f / 16777216.f) - 1.f;
    }
};


/*
    Synths:
    - Each returns a stereo sample at the engine's sample rate
*/
Frames kick() {
    Frames out(rate() / 2);
    Noise noise(1);
    float phase = 0.f;

    for (size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / rate();
        const float freq = 45.f + 110.f * std::exp(-t * 35.f);     // pitch drop
        phase += TWO_PI * freq / rate();

        float v = std::sin(phase) * std::exp(-t * 6.f);
        if (t < 0.003f) v += noise.next() * 0.3f * (1.f - t / 0.003f); // click

        out[i] = { v * 0.9f, v * 0.9f };
    }
    return out;
}

Frames snare() {
    Frames out(rate() / 4);
    Noise left(2), right(3);

    for (size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / rate();
        const float tone = std::sin(TWO_PI * 185.f * t) * std::exp(-t * 25.f) * 0.5f;
        const float env = std::exp(-t * 15.f) * 0.6f;
        out[i] = { tone + left.next() * env, tone + right.next() * env };
    }
    return out;
}

Frames hat(float seconds, float decay) {
    Frames out(size_t(rate() * seconds));
    Noise left(4), right(5);
    float prevL = 0.f, prevR = 0.f;

    for (size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / rate();
        const float env = std::exp(-t * decay) * 0.3f;
        const float l = left.next(), r = right.next();
        out[i] = { (l - prevL) * env, (r - prevR) * env };     // crude high-pass
        prevL = l; prevR = r;
    }
    return out;
}

Frames bass(int note) {
    Frames out(rate() / 2);
    const float freq = midiToHz(note);
    const size_t fade = rate() / 100;

    for (size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / rate();
        float v = 0.f;
        for (int k = 1; k <= 6; ++k)                            // band-limited saw
            v += std::sin(TWO_PI * freq * k * t) / k;

        float env = std::min(1.f, t / 0.005f) * std::exp(-t * 2.f);
        if (i + fade > out.size()) env *= float(out.size() - i) / fade;

        out[i] = { v * env * 0.45f, v * env * 0.45f };
    }
    return out;
}

Frames pad(const std::vector<int>& notes) {
    Frames out(size_t(barSeconds() * 2.0 * rate()));            // two bars
    const float length = float(out.size()) / rate();

    for (size_t i = 0; i < out.size(); ++i) {
        const float t = float(i) / rate();
        float l = 0.f, r = 0.f;

        for (int note : notes) {
            const float f = midiToHz(note);
            l += std::sin(TWO_PI * f * t) + 0.2f * std::sin(TWO_PI * f * 2.f * t);
            r += std::sin(TWO_PI * f * 1.003f * t) + 0.2f * std::sin(TWO_PI * f * 2.006f * t);
        }

        const float env = std::min({ 1.f, t / 0.4f, (length - t) / 0.8f });
        const float gain = env * 0.3f / notes.size();
        out[i] = { l * gain, r * gain };
    }
    return out;
}


/*
    writeWav(path, frames):
    - Write stereo f32 frames to a WAV file with miniaudio's encoder
*/
bool writeWav(const fs::path& path, const Frames& frames) {
    ma_encoder_config cfg = ma_encoder_config_init(ma_encoding_format_wav, ma_format_f32, 2, rate());
    ma_encoder encoder;

    if (ma_encoder_init_file(path.string().c_str(), &cfg, &encoder) != MA_SUCCESS)
        return false;

    ma_uint64 written = 0;
    const ma_result result = ma_encoder_write_pcm_frames(&encoder, frames.data(), frames.size(), &written);
    ma_encoder_uninit(&encoder);

    return result == MA_SUCCESS && written == frames.size();
}


/*
    EditTimer:
    - Times main-thread engine calls, to compare against one audio block
*/
struct EditTimer {
    uint64_t count = 0;
    double totalUs = 0.0;
    double maxUs = 0.0;

    template <class Fn>
    void time(Fn&& fn) {
        const auto begin = Clock::now();
        fn();
        const double us = std::chrono::duration<double, std::micro>(Clock::now() - begin).count();
        ++count;
        totalUs += us;
        maxUs = std::max(maxUs, us);
    }

    void print(const char* name, double blockUs) const {
        std::cout << "  " << name << ": " << count << " calls, avg "
                  << (count ? totalUs / count : 0.0) << " us, max " << maxUs
                  << " us (" << (maxUs / blockUs * 100.0) << "% of one block)\n";
    }
};

} // namespace


bool runBeatDemo(AudioEngine& engine, uint64_t blockFrames) {
    std::cout << "\nBeat demo\n";

    // --- Samples -----------------------------------------------------------

    const fs::path dir = fs::path("bin") / "samples";
    fs::create_directories(dir);

    struct Sample { std::string name; Frames frames; AudioSourceID id; };

    // Chords: Am, F, C, G (two bars each); bass plays each chord's root.
    const std::vector<std::vector<int>> chords = { {57, 60, 64}, {53, 57, 60}, {55, 60, 64}, {55, 59, 62} };
    const std::vector<int> roots = { 33, 29, 36, 31 };

    std::vector<Sample> samples = {
        { "kick",        kick(),               {} },
        { "snare",       snare(),              {} },
        { "hat_closed",  hat(0.06f, 60.f),     {} },
        { "hat_open",    hat(0.35f, 9.f),      {} },
    };
    for (size_t c = 0; c < chords.size(); ++c) {
        samples.push_back({ "bass_" + std::to_string(c), bass(roots[c]), {} });
        samples.push_back({ "pad_" + std::to_string(c), pad(chords[c]), {} });
    }

    for (Sample& s : samples) {
        const fs::path path = dir / (s.name + ".wav");
        if (!writeWav(path, s.frames)) {
            std::cerr << "Could not write " << path.string() << '\n';
            return false;
        }
        s.id = engine.loadAudioSource(path.string());
        if (s.id.index == UINT32_MAX) return false;
    }
    std::cout << "  Wrote and loaded " << samples.size() << " samples to " << dir.string() << '\n';

    auto source = [&](const std::string& name) {
        for (const Sample& s : samples) if (s.name == name) return s.id;
        return AudioSourceID{};
    };

    // --- Tracks ------------------------------------------------------------

    auto makeTrack = [&](const char* name, float gain, float pan) {
        const TrackID t = engine.addTrack(MediaType::AUDIO);
        engine.setTrackName(t, name);
        engine.setTrackGain(t, gain);
        engine.setTrackPan(t, pan);
        return t;
    };

    // Gains leave headroom: kick, bass, hats and pad can all peak on the same step.
    const TrackID kickTrack  = makeTrack("Kick",  0.5f,   0.f);
    const TrackID snareTrack = makeTrack("Snare", 0.35f,  0.f);
    const TrackID hatTrack   = makeTrack("Hats",  0.25f, -0.2f);
    const TrackID bassTrack  = makeTrack("Bass",  0.3f,   0.f);
    const TrackID padTrack   = makeTrack("Pad",   0.3f,   0.f);
    const TrackID churnTrack = makeTrack("Churn", 1.f,    0.f);   // muted target for structural spam
    engine.setTrackMute(churnTrack, true);

    // --- Arrangement -------------------------------------------------------

    std::vector<ClipID> padClips;
    int clipsAdded = 0;

    auto add = [&](TrackID track, AudioSourceID src, uint64_t start, uint64_t end = 0, float gain = 1.f) {
        const ClipID c = engine.addAudioClip(track, src, start, 0, end);
        engine.setClipGain(c, gain);
        ++clipsAdded;
        return c;
    };

    for (int bar = 0; bar < BARS; ++bar) {
        const int chord = (bar / 2) % 4;

        // Pad: one two-bar chord every other bar.
        if (bar % 2 == 0)
            padClips.push_back(add(padTrack, source("pad_" + std::to_string(chord)), at(bar, 0)));

        // Hats: 8ths with accented offbeats; an open hat on step 14 gets
        // choked (tail-trimmed) by the next closed hat.
        for (int s = 0; s < STEPS; s += 2) {
            const bool open = (s == 14);
            add(hatTrack, source(open ? "hat_open" : "hat_closed"), at(bar, s), 0, (s % 4 == 2) ? 1.f : 0.6f);
        }
        if (bar >= 8)                                                   // 16th ghost hats in the second half
            for (int s = 1; s < STEPS; s += 2)
                add(hatTrack, source("hat_closed"), at(bar, s), 0, 0.3f);

        if (bar < 4) continue;                                          // intro: pad and hats only

        // Kick: four-on-the-floor halves, plus a pickup on odd bars that trims the previous kick.
        add(kickTrack, source("kick"), at(bar, 0));
        add(kickTrack, source("kick"), at(bar, 8));
        if (bar % 2 == 1) add(kickTrack, source("kick"), at(bar, 11));

        // Snare: backbeat, with a ghost note on odd bars.
        add(snareTrack, source("snare"), at(bar, 4));
        add(snareTrack, source("snare"), at(bar, 12));
        if (bar % 2 == 1) add(snareTrack, source("snare"), at(bar, 15), 0, 0.3f);

        // Bass: syncopated roots, each clip cut shorter than its sample.
        const int    steps[]   = { 0, 3, 6, 10, 12 };
        const int    lengths[] = { 2, 2, 3, 2, 4 };
        for (int n = 0; n < 5; ++n)
            add(bassTrack, source("bass_" + std::to_string(chord)),
                at(bar, steps[n]), at(bar, steps[n]) + lengths[n] * stepFrames());
    }

    // A clip far past the end of the song, moved back and forth during playback.
    const uint64_t farAway = at(BARS + 100, 0);
    const ClipID mover = engine.addAudioClip(churnTrack, source("kick"), farAway);

    std::cout << "  Built " << clipsAdded << " clips on 6 tracks (" << BARS << " bars at " << BPM << " BPM)\n";

    // --- Playback with live edits -------------------------------------------

    EditTimer structural, parameters;
    bool rollAdded = false, breakdown = false, comeback = false, padCut = false;
    int lastBar = -1;

    engine.setVirtualCursor(0);
    engine.stop();                                                      // seek to 0
    engine.play();

    const auto begin = Clock::now();
    const double songSeconds = BARS * barSeconds() + 1.5;               // let the last pad ring out

    std::cout << "  Playing. Listen for clicks or dropouts.\n";

    for (uint64_t i = 0;; ++i) {
        const double t = std::chrono::duration<double>(Clock::now() - begin).count();
        if (t >= songSeconds) break;
        const int bar = int(t / barSeconds());

        if (bar != lastBar && bar < BARS) {
            std::cout << "  Bar " << (bar + 1) << "/" << BARS << '\n' << std::flush;
            lastBar = bar;
        }

        // Parameter sweeps: atomic writes every loop, no lock.
        parameters.time([&] { engine.setTrackGain(hatTrack, 0.25f + 0.1f * std::sin(TWO_PI * float(t) / 4.f)); });
        parameters.time([&] { engine.setTrackPan(padTrack, 0.6f * std::sin(TWO_PI * float(t) / 8.f)); });

        // Structural spam on the muted track: add, remove and move far ahead of the playhead.
        structural.time([&] {
            const ClipID temp = engine.addAudioClip(churnTrack, source("snare"), farAway + (i % 8 + 1) * barFrames());
            engine.removeClip(temp);
        });
        structural.time([&] { engine.moveClip(mover, (i % 2) ? -int64_t(stepFrames()) : int64_t(stepFrames())); });

        // Audible arrangement edits, made ahead of where they play.
        if (!rollAdded && bar >= 6) {
            // Snare roll across the second half of bar 12: overwrites the existing snares there.
            structural.time([&] {
                for (int s = 8; s < STEPS; ++s)
                    add(snareTrack, source("snare"), at(11, s), at(11, s + 1), 0.3f + 0.1f * (s - 8));
            });
            rollAdded = true;
        }
        if (!padCut && bar >= 10) {
            // Cut the last pad chord to one bar, so the song ends on drums.
            structural.time([&] { engine.resizeClipEnd(padClips.back(), -int64_t(barFrames())); });
            padCut = true;
        }
        if (!breakdown && bar >= 12) {
            parameters.time([&] { engine.setTrackMute(kickTrack, true); engine.setTrackMute(bassTrack, true); });
            breakdown = true;
        }
        if (!comeback && bar >= 14) {
            parameters.time([&] { engine.setTrackMute(kickTrack, false); engine.setTrackMute(bassTrack, false); });
            comeback = true;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    engine.stop();

    const double blockUs = double(blockFrames) / rate() * 1e6;
    std::cout << "  Done. One audio block = " << blockUs << " us.\n";
    structural.print("Structural edits (lock)", blockUs);
    parameters.print("Parameter edits (atomic)", blockUs);

    for (TrackID t : { kickTrack, snareTrack, hatTrack, bassTrack, padTrack, churnTrack })
        engine.removeTrack(t);

    return true;
}
