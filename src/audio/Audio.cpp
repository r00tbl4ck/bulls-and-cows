#include "Audio.h"

#include <algorithm>
#include <cmath>

namespace bc {

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr int kRate = 44100;

struct Note { float freq, start, dur, gain; int wave; };  // wave: 0 sine, 1 soft saw, 2 square-ish

std::vector<float> synth(const std::vector<Note>& notes, float tail = 0.05f) {
    float total = 0;
    for (const auto& n : notes) total = std::max(total, n.start + n.dur);
    std::vector<float> out(static_cast<std::size_t>((total + tail) * kRate), 0.f);
    for (const auto& n : notes) {
        const auto first = static_cast<std::size_t>(n.start * kRate);
        const auto count = static_cast<std::size_t>(n.dur * kRate);
        float phase = 0;
        for (std::size_t i = 0; i < count && first + i < out.size(); ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(count);
            const float attack = std::min(1.f, static_cast<float>(i) / (0.004f * kRate));
            const float env = attack * std::exp(-4.5f * t);
            phase += 2 * kPi * n.freq / kRate;
            float s;
            switch (n.wave) {
            case 1: s = 0.6f * std::sin(phase) + 0.25f * std::sin(2 * phase) + 0.15f * std::sin(3 * phase); break;
            case 2: s = 0.7f * std::sin(phase) + 0.2f * std::sin(3 * phase) + 0.1f * std::sin(5 * phase); break;
            default: s = 0.85f * std::sin(phase) + 0.15f * std::sin(2 * phase); break;
            }
            out[first + i] += s * env * n.gain;
        }
    }
    return out;
}
}  // namespace

AudioEngine::AudioEngine() {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        error_ = SDL_GetError();
        return;
    }
    SDL_AudioSpec want{};
    want.freq = kRate;
    want.format = AUDIO_F32SYS;
    want.channels = 2;
    want.samples = 512;
    want.callback = &AudioEngine::callback;
    want.userdata = this;
    device_ = SDL_OpenAudioDevice(nullptr, 0, &want, &spec_, 0);
    if (device_ == 0) {
        error_ = SDL_GetError();
        return;
    }
    build();
    SDL_PauseAudioDevice(device_, 0);
}

AudioEngine::~AudioEngine() {
    if (device_) SDL_CloseAudioDevice(device_);
}

void AudioEngine::build() {
    auto set = [this](Sfx s, std::vector<float> v) { bank_[static_cast<std::size_t>(s)] = std::move(v); };
    set(Sfx::Key, synth({{1100, 0, 0.045f, 0.30f, 0}}));
    set(Sfx::Delete, synth({{620, 0, 0.05f, 0.28f, 0}}));
    set(Sfx::Click, synth({{780, 0, 0.04f, 0.28f, 0}}));
    set(Sfx::Step, synth({{900, 0, 0.03f, 0.22f, 0}}));
    set(Sfx::Toggle, synth({{560, 0, 0.05f, 0.28f, 0}, {840, 0.045f, 0.07f, 0.28f, 0}}));
    set(Sfx::Submit, synth({{440, 0, 0.07f, 0.35f, 1}, {660, 0.06f, 0.10f, 0.35f, 1}}));
    set(Sfx::Error, synth({{150, 0, 0.16f, 0.40f, 2}, {130, 0.09f, 0.16f, 0.40f, 2}}));
    set(Sfx::Hint, synth({{988, 0, 0.12f, 0.30f, 0}, {1319, 0.09f, 0.20f, 0.30f, 0}, {1976, 0.18f, 0.25f, 0.18f, 0}}));
    set(Sfx::Reveal, synth({{1500, 0, 0.04f, 0.16f, 0}}));
    set(Sfx::Warning, synth({{880, 0, 0.06f, 0.25f, 2}}));
    set(Sfx::Win, synth({{523, 0, 0.16f, 0.35f, 1}, {659, 0.11f, 0.16f, 0.35f, 1}, {784, 0.22f, 0.16f, 0.35f, 1},
                          {1047, 0.33f, 0.45f, 0.38f, 1}}));
    set(Sfx::Lose, synth({{440, 0, 0.22f, 0.35f, 2}, {349, 0.2f, 0.22f, 0.35f, 2}, {294, 0.4f, 0.22f, 0.35f, 2},
                           {220, 0.6f, 0.55f, 0.38f, 2}}));
}

void AudioEngine::play(Sfx s, float volume) {
    if (!device_ || volume <= 0.f) return;
    const auto& data = bank_[static_cast<std::size_t>(s)];
    if (data.empty()) return;
    SDL_LockAudioDevice(device_);
    Voice* slot = nullptr;
    for (auto& v : voices_) if (!v.data) { slot = &v; break; }
    if (!slot) slot = &voices_[0];  // steal the oldest
    *slot = Voice{&data, 0, std::clamp(volume, 0.f, 1.f)};
    SDL_UnlockAudioDevice(device_);
}

void AudioEngine::callback(void* user, Uint8* stream, int len) {
    auto* self = static_cast<AudioEngine*>(user);
    auto* out = reinterpret_cast<float*>(stream);
    const int channels = std::max<int>(1, self->spec_.channels);
    self->mix(out, len / static_cast<int>(sizeof(float)) / channels);
}

void AudioEngine::mix(float* out, int frames) {
    const int channels = std::max<int>(1, spec_.channels);
    for (int i = 0; i < frames * channels; ++i) out[i] = 0.f;
    for (auto& v : voices_) {
        if (!v.data) continue;
        for (int f = 0; f < frames && v.pos < v.data->size(); ++f, ++v.pos) {
            const float s = (*v.data)[v.pos] * v.gain;
            for (int c = 0; c < channels; ++c) out[f * channels + c] += s;
        }
        if (v.pos >= v.data->size()) v = Voice{};
    }
    for (int i = 0; i < frames * channels; ++i) out[i] = std::clamp(out[i], -1.f, 1.f);
}

}  // namespace bc
