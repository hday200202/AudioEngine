// Test file for audio engine

#define MINIAUDIO_IMPLEMENTATION

#include <iostream>
#include <string>

#include "Audio/AudioEngine.hpp"
#include "Audio/AudioSource.hpp"
#include "Audio/AudioClip.hpp"

int main() {
    const std::string filePath = "sword.wav";
    AudioSource* source = nullptr;

    {
        // The engine goes first: it sets the sample rate sources are loaded at.
        AudioEngine engine(AEConfig{});

        source = new AudioSource(filePath);
        if (!source->isLoaded()) {
            std::cerr << "Run this from the folder that contains " << filePath << std::endl;
            delete source;
            return 1;
        }

        const double seconds = double(source->getSize()) / double(source->getSampleRate());
        std::cout << "Loaded " << filePath << ": " << source->getSize() << " frames, " << seconds << " s" << std::endl;

        Track* track = engine.addTrack(TrackType::AUDIO);
        if (!track) {
            std::cerr << "Could not add an audio track" << std::endl;
            delete source;
            return 1;
        }

        // The track owns the clip from here on and deletes it.
        AudioClip* clip = new AudioClip(*source);
        if (!track->addClip(clip)) {
            std::cerr << "Track rejected the clip" << std::endl;
            delete clip;
            delete source;
            return 1;
        }

        std::cout << "Clip on the timeline at " << clip->getStart() << " - " << clip->getEnd() << std::endl;

        engine.play();
        std::cout << "Playing. Press Enter to quit." << std::endl;
        std::cin.get();
        engine.stop();
    }   // engine destroyed here: the audio thread is stopped and the track and clip are deleted

    // Only now is it safe to free the samples the clip was reading.
    delete source;
    return 0;
}
