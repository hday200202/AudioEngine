// Test file for audio engine

#define MINIAUDIO_IMPLEMENTATION

#include "Audio/AudioSource.hpp"
#include "Audio/AudioClip.hpp"

int main() {
    AudioSource audioSource("sword.wav", 48000);

    if (audioSource.getSampleRate() != 0)
        std::cout << "AudioSource: loaded sword.wav" << std::endl;

    return 0;
}