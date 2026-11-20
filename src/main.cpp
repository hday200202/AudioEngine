// Engine tests followed by manual sword.wav playback.
//
// Each section builds its own tracks and removes them at the end, so the
// only thing left playing afterwards is the playback track.

#include <iostream>
#include <string>
#include <vector>

#include "Audio/AudioEngine.hpp"

static unsigned failures = 0;

static void check(bool passed, const char* description) {
    std::cout << (passed ? "  PASS: " : "  FAIL: ") << description << '\n';
    if (!passed) ++failures;
}

static void section(const char* name) { std::cout << '\n' << name << '\n'; }

static bool same(TrackID a, TrackID b) { return a.index == b.index && a.generation == b.generation; }
static bool same(ClipID a, ClipID b) { return a.index == b.index && a.generation == b.generation; }
static bool same(AudioSourceID a, AudioSourceID b) { return a.index == b.index && a.generation == b.generation; }

static bool valid(TrackID id) { return id.index != UINT32_MAX; }
static bool valid(ClipID id) { return id.index != UINT32_MAX; }
static bool valid(AudioSourceID id) { return id.index != UINT32_MAX; }

// Start, end and offset in one call, so each placement check is one line.
static bool placed(const AudioEngine& e, ClipID id, uint64_t start, uint64_t end, uint64_t offset) {
    return e.getClipStart(id) == start && e.getClipEnd(id) == end && e.getClipOffset(id) == offset;
}

static bool contains(const std::vector<TrackID>& ids, TrackID id) {
    for (TrackID t : ids) if (same(t, id)) return true;
    return false;
}

static bool contains(const std::vector<ClipID>& ids, ClipID id) {
    for (ClipID c : ids) if (same(c, id)) return true;
    return false;
}


static void trackIDTests(AudioEngine& engine) {
    section("Track IDs");

    const TrackID first = engine.addTrack(MediaType::AUDIO);
    const TrackID second = engine.addTrack(MediaType::AUDIO);
    check(valid(first) && valid(second) && first.index != second.index,
          "New tracks receive distinct valid indices");

    engine.removeTrack(first);
    engine.removeTrack(first);
    const TrackID replacement = engine.addTrack(MediaType::AUDIO);
    check(replacement.index == first.index && replacement.generation == first.generation + 1,
          "Reusing a slot increments its generation");

    // Neither a repeated removal nor a stale ID should free an occupied slot.
    engine.removeTrack(first);
    engine.removeTrack(TrackID{});
    const TrackID third = engine.addTrack(MediaType::AUDIO);
    check(valid(third) && third.index != replacement.index && third.index != second.index,
          "Repeated, stale, and invalid removals preserve live tracks");

    engine.removeTrack(replacement);
    const TrackID reused = engine.addTrack(MediaType::AUDIO);
    check(reused.index == replacement.index && reused.generation == replacement.generation + 1,
          "The current ID can remove its track and free its slot");

    check(!valid(engine.addTrack(MediaType::MIDI)), "MIDI tracks are rejected for now");

    const std::vector<TrackID> live = engine.getTracks();
    check(live.size() == 3 && contains(live, second) && contains(live, third) && contains(live, reused),
          "getTracks returns exactly the live tracks");

    engine.removeTrack(second);
    engine.removeTrack(third);
    engine.removeTrack(reused);
    check(engine.getTracks().empty(), "getTracks is empty after removing every track");
}


static void sourceTests(AudioEngine& engine, AudioSourceID source) {
    section("Audio sources");

    check(!valid(engine.loadAudioSource("does_not_exist.wav")), "A missing file returns an invalid ID");
    check(!valid(engine.loadAudioSource("CMakeLists.txt")), "A file that isn't audio returns an invalid ID");

    // A second copy of the source, so unloading can't break the shared one.
    const AudioSourceID extra = engine.loadAudioSource("sword.wav");
    check(valid(extra) && !same(extra, source), "Loading the same file again gives a new ID");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    const ClipID clip = engine.addAudioClip(track, extra, 0, 0, 1000);

    engine.unloadAudioSource(extra);
    check(valid(engine.addAudioClip(track, extra, 2000, 0, 3000)),
          "Unloading is refused while a clip still uses the source");

    engine.removeTrack(track);
    engine.unloadAudioSource(extra);
    const TrackID other = engine.addTrack(MediaType::AUDIO);
    check(!valid(engine.addAudioClip(other, extra, 0, 0, 1000)),
          "Unloading succeeds once no clip uses the source");
    check(!valid(engine.getClipSource(clip)), "A removed clip has no source");

    engine.removeTrack(other);
}


static void clipIDTests(AudioEngine& engine, AudioSourceID source) {
    section("Clip IDs and getters");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    const ClipID original = engine.addAudioClip(track, source);
    check(valid(original), "Create and attach an audio clip");

    engine.removeClip(original);
    engine.removeClip(original);
    const ClipID replacement = engine.addAudioClip(track, source);
    // The free list is FIFO, so the replacement may get an older free slot;
    // either way the removed clip's ID must stop working.
    check(valid(replacement) && !same(replacement, original) && !valid(engine.getClipTrack(original)),
          "A removed clip's ID is stale and never matches the new clip");

    engine.removeClip(original);
    engine.removeClip(ClipID{});
    check(valid(engine.getClipTrack(replacement)), "Stale and invalid clip removals preserve the live clip");
    engine.removeClip(replacement);

    const ClipID clip = engine.addAudioClip(track, source, 1000, 200, 5000);
    check(placed(engine, clip, 1000, 5000, 200), "Start, end and offset are stored as given");
    check(same(engine.getClipTrack(clip), track), "getClipTrack returns the clip's track");
    check(same(engine.getClipSource(clip), source), "getClipSource returns the clip's source");

    const ClipID whole = engine.addAudioClip(track, source, 10000);
    check(engine.getClipEnd(whole) > 10000 && engine.getClipOffset(whole) == 0,
          "end = 0 makes the clip as long as the source");

    check(!valid(engine.addAudioClip(TrackID{}, source)), "Adding to an invalid track fails");
    check(!valid(engine.addAudioClip(track, AudioSourceID{})), "Adding from an invalid source fails");

    engine.removeTrack(track);
    check(!valid(engine.getClipTrack(clip)) && !valid(engine.getClipTrack(whole)),
          "Removing a track removes its clips");
}


static void staleIDTests(AudioEngine& engine) {
    section("Stale IDs");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    engine.removeTrack(track);

    check(!engine.setTrackGain(track, 1.f) && !engine.setTrackPan(track, 0.f) &&
          !engine.setTrackMute(track, true) && !engine.setTrackSolo(track, true) &&
          !engine.setTrackName(track, "x"),
          "Track setters return false");
    check(engine.getTrackGain(track) == INVALID_GAIN, "getTrackGain returns INVALID_GAIN");
    check(engine.getTrackPan(track) == INVALID_PAN, "getTrackPan returns INVALID_PAN");
    check(!engine.isTrackMuted(track) && !engine.isTrackSoloed(track), "Mute and solo return false");
    check(engine.getTrackName(track).empty(), "getTrackName returns an empty name");

    const ClipID clip{};
    check(!engine.setClipGain(clip, 1.f) && !engine.setClipPan(clip, 0.f), "Clip setters return false");
    check(engine.getClipGain(clip) == INVALID_GAIN && engine.getClipPan(clip) == INVALID_PAN,
          "Clip gain and pan return the invalid values");
    check(engine.getClipStart(clip) == INVALID_POSITION && engine.getClipEnd(clip) == INVALID_POSITION &&
          engine.getClipOffset(clip) == INVALID_POSITION,
          "Clip positions return INVALID_POSITION");
    check(!valid(engine.getClipTrack(clip)) && !valid(engine.getClipSource(clip)),
          "Clip track and source return invalid IDs");
    check(!valid(engine.getClipAt(track, 0)) && engine.getClipsInRange(track, 0, 100000).empty(),
          "Queries on a removed track return nothing");
}


static void parameterTests(AudioEngine& engine, AudioSourceID source) {
    section("Parameters");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    check(engine.getTrackGain(track) == 1.f && engine.getTrackPan(track) == 0.f &&
          !engine.isTrackMuted(track) && !engine.isTrackSoloed(track),
          "New track defaults: gain 1, pan 0, unmuted, unsoloed");

    check(engine.setTrackGain(track, 0.5f) && engine.getTrackGain(track) == 0.5f, "Set track gain");
    check(engine.setTrackPan(track, -0.25f) && engine.getTrackPan(track) == -0.25f, "Set track pan");
    check(engine.setTrackMute(track, true) && engine.isTrackMuted(track), "Mute a track");
    check(engine.setTrackSolo(track, true) && engine.isTrackSoloed(track), "Solo a track");

    engine.setTrackGain(track, 5.f);
    engine.setTrackPan(track, 3.f);
    check(engine.getTrackGain(track) == 2.f && engine.getTrackPan(track) == 1.f,
          "Track gain and pan are clamped");

    check(engine.setTrackName(track, "Drums") && engine.getTrackName(track) == "Drums", "Rename a track");
    check(!engine.setTrackName(track, "") && engine.getTrackName(track) == "Drums",
          "An empty name is rejected");

    const ClipID clip = engine.addAudioClip(track, source, 0, 0, 1000);
    check(engine.getClipGain(clip) == 1.f && engine.getClipPan(clip) == 0.f,
          "New clip defaults: gain 1, pan 0");
    check(engine.setClipGain(clip, 0.25f) && engine.getClipGain(clip) == 0.25f, "Set clip gain");
    check(engine.setClipPan(clip, 0.75f) && engine.getClipPan(clip) == 0.75f, "Set clip pan");

    engine.setClipGain(clip, -1.f);
    engine.setClipPan(clip, -9.f);
    check(engine.getClipGain(clip) == 0.f && engine.getClipPan(clip) == -1.f,
          "Clip gain and pan are clamped");

    engine.removeTrack(track);
}


static void overwriteTests(AudioEngine& engine, AudioSourceID source) {
    section("Overwrite on add");

    const TrackID track = engine.addTrack(MediaType::AUDIO);

    // Tail trim: the new clip covers the end of an existing one.
    const ClipID tail = engine.addAudioClip(track, source, 0, 0, 10000);
    engine.addAudioClip(track, source, 5000, 0, 15000);
    check(placed(engine, tail, 0, 5000, 0), "Tail trim: existing clip ends where the new one starts");
    engine.removeTrack(track);

    // Head trim: the new clip covers the start; the offset moves with the start.
    const TrackID track2 = engine.addTrack(MediaType::AUDIO);
    const ClipID head = engine.addAudioClip(track2, source, 10000, 0, 20000);
    engine.addAudioClip(track2, source, 5000, 0, 15000);
    check(placed(engine, head, 15000, 20000, 5000), "Head trim: start and offset both move by 5000");
    engine.removeTrack(track2);

    // Full cover: the existing clip is deleted.
    const TrackID track3 = engine.addTrack(MediaType::AUDIO);
    const ClipID covered = engine.addAudioClip(track3, source, 2000, 0, 3000);
    const ClipID cover = engine.addAudioClip(track3, source, 1000, 0, 4000);
    check(!valid(engine.getClipTrack(covered)), "Full cover: the covered clip is deleted");
    check(valid(engine.getClipTrack(cover)), "Full cover: the new clip survives");
    engine.removeTrack(track3);

    // Exact same range: replaced.
    const TrackID track4 = engine.addTrack(MediaType::AUDIO);
    const ClipID first = engine.addAudioClip(track4, source, 0, 0, 5000);
    const ClipID second = engine.addAudioClip(track4, source, 0, 100, 5000);
    check(!valid(engine.getClipTrack(first)) && placed(engine, second, 0, 5000, 100),
          "Same range: the old clip is replaced");
    engine.removeTrack(track4);

    // Split: the new clip lands inside an existing one.
    const TrackID track5 = engine.addTrack(MediaType::AUDIO);
    const ClipID big = engine.addAudioClip(track5, source, 0, 0, 30000);
    engine.setClipGain(big, 0.5f);
    engine.setClipPan(big, -0.5f);
    const ClipID middle = engine.addAudioClip(track5, source, 10000, 0, 20000);
    const ClipID right = engine.getClipAt(track5, 25000);

    check(placed(engine, big, 0, 10000, 0), "Split: left piece keeps the original start");
    check(placed(engine, middle, 10000, 20000, 0), "Split: new clip is untouched");
    check(valid(right) && !same(right, big) && placed(engine, right, 20000, 30000, 20000),
          "Split: right piece starts after the new clip with the offset shifted");
    check(engine.getClipGain(right) == 0.5f && engine.getClipPan(right) == -0.5f,
          "Split: right piece copies gain and pan");
    check(same(engine.getClipSource(right), source) && same(engine.getClipTrack(right), track5),
          "Split: right piece has the same source and track");
    engine.removeTrack(track5);

    // Clips on other tracks are never touched.
    const TrackID a = engine.addTrack(MediaType::AUDIO);
    const TrackID b = engine.addTrack(MediaType::AUDIO);
    const ClipID onA = engine.addAudioClip(a, source, 0, 0, 10000);
    engine.addAudioClip(b, source, 0, 0, 10000);
    check(placed(engine, onA, 0, 10000, 0), "Overlap on another track doesn't overwrite");
    engine.removeTrack(a);
    engine.removeTrack(b);
}


static void queryTests(AudioEngine& engine, AudioSourceID source) {
    section("Position queries");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    const ClipID a = engine.addAudioClip(track, source, 0, 0, 1000);
    const ClipID b = engine.addAudioClip(track, source, 2000, 0, 3000);
    const ClipID c = engine.addAudioClip(track, source, 4000, 0, 5000);

    check(same(engine.getClipAt(track, 0), a) && same(engine.getClipAt(track, 999), a),
          "getClipAt finds a clip from its start to just before its end");
    check(!valid(engine.getClipAt(track, 1000)), "getClipAt treats the end as exclusive");
    check(!valid(engine.getClipAt(track, 1500)), "getClipAt returns an invalid ID in empty space");

    const std::vector<ClipID> some = engine.getClipsInRange(track, 500, 2500);
    check(some.size() == 2 && contains(some, a) && contains(some, b), "getClipsInRange finds partial overlaps");

    const std::vector<ClipID> all = engine.getClipsInRange(track, 0, 10000);
    check(all.size() == 3 && contains(all, c), "getClipsInRange finds every clip in a wide range");

    check(engine.getClipsInRange(track, 1000, 2000).empty(), "Clips that only touch the range edges are excluded");
    check(engine.getClipsInRange(track, 2200, 2800).size() == 1, "A clip covering the whole range is found");

    engine.removeTrack(track);
}


static void editTests(AudioEngine& engine, AudioSourceID source) {
    section("Move and resize");

    const TrackID track = engine.addTrack(MediaType::AUDIO);
    const ClipID clip = engine.addAudioClip(track, source, 1000, 500, 2000);

    engine.moveClip(clip, 500);
    check(placed(engine, clip, 1500, 2500, 500), "Move right keeps length and offset");
    engine.moveClip(clip, -1500);
    check(placed(engine, clip, 0, 1000, 500), "Move left to exactly 0");
    engine.moveClip(clip, -1);
    check(placed(engine, clip, 0, 1000, 500), "Moving before 0 is rejected");
    engine.moveClip(clip, 1000);

    engine.resizeClipStart(clip, -200);
    check(placed(engine, clip, 800, 2000, 300), "Extending the start moves the offset back");
    engine.resizeClipStart(clip, -400);
    check(placed(engine, clip, 800, 2000, 300), "Extending the start past offset 0 is rejected");
    engine.resizeClipStart(clip, 300);
    check(placed(engine, clip, 1100, 2000, 600), "Trimming the start moves the offset forward");
    engine.resizeClipStart(clip, 900);
    check(placed(engine, clip, 1100, 2000, 600), "Trimming the start to zero length is rejected");

    engine.resizeClipEnd(clip, 500);
    check(placed(engine, clip, 1100, 2500, 600), "Extending the end keeps start and offset");
    engine.resizeClipEnd(clip, -400);
    check(placed(engine, clip, 1100, 2100, 600), "Trimming the end keeps start and offset");
    engine.resizeClipEnd(clip, -1000);
    check(placed(engine, clip, 1100, 2100, 600), "Trimming the end to zero length is rejected");

    engine.moveClip(ClipID{}, 100);
    engine.resizeClipStart(ClipID{}, 100);
    engine.resizeClipEnd(ClipID{}, 100);
    check(placed(engine, clip, 1100, 2100, 600), "Edits on an invalid ID change nothing");

    engine.removeTrack(track);

    section("Move and resize overwrite");

    const TrackID t = engine.addTrack(MediaType::AUDIO);
    const ClipID left = engine.addAudioClip(t, source, 0, 0, 1000);
    const ClipID mover = engine.addAudioClip(t, source, 2000, 0, 3000);

    engine.moveClip(mover, -1500);
    check(placed(engine, mover, 500, 1500, 0), "Moved clip lands where asked");
    check(placed(engine, left, 0, 500, 0), "Moving onto a clip trims it");

    const ClipID next = engine.addAudioClip(t, source, 2000, 0, 3000);
    engine.resizeClipEnd(mover, 1000);
    check(placed(engine, next, 2500, 3000, 500), "Extending the end trims the next clip's head");

    engine.resizeClipStart(next, -500);
    check(placed(engine, next, 2000, 3000, 0), "Extending the start back to offset 0");
    check(placed(engine, mover, 500, 2000, 0), "Extending the start trims the previous clip's tail");

    engine.moveClip(left, 400);
    check(placed(engine, left, 400, 900, 0), "Moved clip keeps its length");
    check(placed(engine, mover, 900, 2000, 400), "Moving onto a clip's head trims it and shifts its offset");

    const ClipID small = engine.addAudioClip(t, source, 5000, 0, 5500);
    engine.moveClip(small, -3800);
    check(placed(engine, small, 1200, 1700, 0), "Moving into the middle of a clip");
    check(placed(engine, mover, 900, 1200, 400), "The clip moved into is split: left piece");
    const ClipID piece = engine.getClipAt(t, 1800);
    check(valid(piece) && placed(engine, piece, 1700, 2000, 1200), "The clip moved into is split: right piece");

    engine.removeTrack(t);
}


static void moveToTrackTests(AudioEngine& engine, AudioSourceID source) {
    section("Move clip to track");

    const TrackID from = engine.addTrack(MediaType::AUDIO);
    const TrackID to = engine.addTrack(MediaType::AUDIO);

    const ClipID clip = engine.addAudioClip(from, source, 1000, 0, 2000);
    const ClipID stays = engine.addAudioClip(from, source, 5000, 0, 6000);
    const ClipID existing = engine.addAudioClip(to, source, 1500, 0, 3000);

    engine.moveClipToTrack(clip, to);
    check(same(engine.getClipTrack(clip), to), "The clip's track is updated");
    check(placed(engine, clip, 1000, 2000, 0), "The clip keeps its position");
    check(!valid(engine.getClipAt(from, 1500)), "The old track no longer has it");
    check(same(engine.getClipAt(to, 1500), clip), "The new track finds it by position");
    check(placed(engine, existing, 2000, 3000, 500), "Overlaps are overwritten on the new track");
    check(placed(engine, stays, 5000, 6000, 0), "Other clips on the old track are untouched");

    engine.moveClipToTrack(clip, TrackID{});
    check(same(engine.getClipTrack(clip), to), "Moving to an invalid track does nothing");

    engine.moveClipToTrack(clip, to);
    check(same(engine.getClipTrack(clip), to) && placed(engine, clip, 1000, 2000, 0),
          "Moving to the same track keeps the clip");

    engine.removeTrack(to);
    check(!valid(engine.getClipTrack(clip)), "Removing the new track removes the moved clip");
    check(valid(engine.getClipTrack(stays)), "The old track's clips survive");

    engine.removeTrack(from);
}


static void playbackStressTest(AudioEngine& engine, AudioSourceID source) {
    section("Edits during playback");

    // Muted, so the stress loop is silent while the audio thread renders.
    const TrackID track = engine.addTrack(MediaType::AUDIO);
    engine.setTrackMute(track, true);
    const ClipID clip = engine.addAudioClip(track, source, 0, 0, 20000);

    engine.play();
    for (int i = 0; i < 5000; ++i) {
        engine.moveClip(clip, 1);
        engine.moveClip(clip, -1);
        const ClipID temp = engine.addAudioClip(track, source, 40000, 0, 41000);
        engine.removeClip(temp);
        engine.setClipGain(clip, (i % 2) ? 1.f : 0.5f);
    }
    engine.stop();

    check(placed(engine, clip, 0, 20000, 0), "5000 edit rounds while playing leave the clip intact");
    check(engine.getClipsInRange(track, 0, 100000).size() == 1, "No temporary clips are left behind");

    engine.removeTrack(track);
}


int main() {
    AudioEngine engine(AEConfig{});

    trackIDTests(engine);

    const AudioSourceID source = engine.loadAudioSource("sword.wav");
    check(valid(source), "Load sword.wav from the working directory");
    if (!valid(source)) return 1;

    sourceTests(engine, source);
    clipIDTests(engine, source);
    staleIDTests(engine);
    parameterTests(engine, source);
    overwriteTests(engine, source);
    queryTests(engine, source);
    editTests(engine, source);
    moveToTrackTests(engine, source);
    playbackStressTest(engine, source);

    std::cout << '\n';
    if (failures) {
        std::cerr << failures << " check(s) failed; skipping playback.\n";
        return 1;
    }

    const TrackID playbackTrack = engine.addTrack(MediaType::AUDIO);
    engine.addAudioClip(playbackTrack, source);

    std::cout << "All tests passed. Playing sword.wav from the start.\n"
              << "Press Enter to quit.\n" << std::flush;
    engine.play();
    std::cin.get();

    // Destruction stops the device before deleting tracks, clips, and sources.
    return 0;
}
