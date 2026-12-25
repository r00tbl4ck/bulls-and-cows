#pragma once
// Tiny synthesiser + mixer: every sound effect is generated procedurally at
// start-up, so the game needs no audio asset files.
#include <SDL.h>

#include <array>
#include <string>
#include <vector>

namespace bc {

enum class Sfx { Key, Delete, Click, Toggle, Step, Submit, Error, Hint, Reveal, Win, Lose, Warning, Count };

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();
    AudioEngine(const AudioEngine&) = delete;
    AudioEngine& operator=(const AudioEngine&) = delete;

    /// False when no audio device could be opened (headless machine, no sound card...).
    bool available() const { return device_ != 0; }
    const char* error() const { return error_.c_str(); }
    /// Play a sound at the given volume (0..1). Does nothing if audio is unavailable.
    void play(Sfx s, float volume);

private:
    struct Voice { const std::vector<float>* data = nullptr; std::size_t pos = 0; float gain = 0.f; };
    static void callback(void* user, Uint8* stream, int len);
    void mix(float* out, int frames);
    void build();

    SDL_AudioDeviceID device_ = 0;
    SDL_AudioSpec spec_{};
    std::string error_;
    std::array<std::vector<float>, static_cast<std::size_t>(Sfx::Count)> bank_;
    std::array<Voice, 16> voices_{};
};

}  // namespace bc
