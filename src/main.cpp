// Engine ID tests followed by manual sword.wav playback.

#include <iostream>

#include "Audio/AudioEngine.hpp"

int main() {
    AudioEngine engine(AEConfig{});
    unsigned failures = 0;
    const auto check = [&failures](bool passed, const char* description) {
        std::cout << (passed ? "PASS: " : "FAIL: ") << description << '\n';
        if (!passed) ++failures;
    };

    // Keep playback paused while editing until the pending-edit queue exists.
    const TrackID first = engine.addTrack(TrackType::AUDIO);
    const TrackID second = engine.addTrack(TrackType::AUDIO);
    check(first.index != UINT32_MAX && second.index != UINT32_MAX &&
          first.index != second.index, "New tracks receive distinct valid indices");

    engine.removeTrack(first);
    engine.removeTrack(first);
    const TrackID replacement = engine.addTrack(TrackType::AUDIO);
    check(replacement.index == first.index &&
          replacement.generation == first.generation + 1,
          "Reusing a slot increments its generation");

    // Neither a repeated removal nor a stale ID should free an occupied slot.
    engine.removeTrack(first);
    engine.removeTrack(TrackID{});
    const TrackID third = engine.addTrack(TrackType::AUDIO);
    check(third.index != UINT32_MAX && third.index != replacement.index &&
          third.index != second.index,
          "Repeated, stale, and invalid removals preserve live tracks");

    engine.removeTrack(replacement);
    const TrackID reused = engine.addTrack(TrackType::AUDIO);
    check(reused.index == replacement.index &&
          reused.generation == replacement.generation + 1,
          "The current ID can remove its track and free its slot");

    engine.removeTrack(second);
    engine.removeTrack(third);
    engine.removeTrack(reused);

    const AudioSourceID source = engine.loadAudioSource("sword.wav");
    check(source.index != UINT32_MAX, "Load sword.wav from the working directory");
    if (source.index == UINT32_MAX) return 1;

    const TrackID playbackTrack = engine.addTrack(TrackType::AUDIO);
    const ClipID original = engine.addAudioClip(playbackTrack, source);
    check(original.index != UINT32_MAX, "Create and attach an audio clip");
    if (original.index == UINT32_MAX) return 1;

    engine.removeClip(original);
    engine.removeClip(original);
    const ClipID replacementClip = engine.addAudioClip(playbackTrack, source);
    check(replacementClip.index == original.index &&
          replacementClip.generation == original.generation + 1,
          "Clip slots are reused with a new generation");

    engine.removeClip(original);
    engine.removeClip(ClipID{});
    engine.removeClip(replacementClip);
    const ClipID playbackClip = engine.addAudioClip(playbackTrack, source);
    check(playbackClip.index == replacementClip.index &&
          playbackClip.generation == replacementClip.generation + 1,
          "Stale clip removal preserves the replacement clip");

    if (failures) {
        std::cerr << "Tests failed; skipping playback.\n";
        return 1;
    }

    std::cout << "All ID tests passed. Playing sword.wav from the start.\n"
              << "Press Enter to quit.\n" << std::flush;
    engine.play();
    std::cin.get();

    // Destruction stops the device before deleting tracks, clips, and sources.
    return 0;
}
