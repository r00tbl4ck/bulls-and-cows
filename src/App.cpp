#include "App.h"

#include <algorithm>
#include <stdexcept>

#include "ui/screens/GameScreen.h"
#include "ui/screens/HelpScreen.h"
#include "ui/screens/MenuScreen.h"
#include "ui/screens/ResultScreen.h"
#include "ui/screens/SettingsScreen.h"
#include "ui/screens/StatsScreen.h"

namespace bc {

App::App(const Config& cfg) {
    if (SDL_InitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0)
        throw std::runtime_error(std::string("SDL video init failed: ") + SDL_GetError());
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "linear");
    SDL_SetHint(SDL_HINT_VIDEO_ALLOW_SCREENSAVER, "1");

    window_ = SDL_CreateWindow("Bulls & Cows", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, cfg.width, cfg.height,
                               SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | (cfg.headless ? SDL_WINDOW_HIDDEN : SDL_WINDOW_SHOWN));
    if (!window_) throw std::runtime_error(std::string("Cannot create window: ") + SDL_GetError());
    SDL_SetWindowMinimumSize(window_, 640, 480);

    Uint32 flags = cfg.headless ? SDL_RENDERER_SOFTWARE : SDL_RENDERER_ACCELERATED;
    if (cfg.vsync && !cfg.headless) flags |= SDL_RENDERER_PRESENTVSYNC;
    renderer_ = SDL_CreateRenderer(window_, -1, flags);
    if (!renderer_) renderer_ = SDL_CreateRenderer(window_, -1, SDL_RENDERER_SOFTWARE);  // graceful fallback
    if (!renderer_) {
        const std::string err = SDL_GetError();
        SDL_DestroyWindow(window_);
        throw std::runtime_error("Cannot create renderer: " + err);
    }
    try {
        gfx_ = std::make_unique<ui::Gfx>(window_, renderer_);
        ui_ = std::make_unique<ui::Ui>(*gfx_);
    } catch (...) {
        ui_.reset();
        gfx_.reset();
        SDL_DestroyRenderer(renderer_);
        SDL_DestroyWindow(window_);
        throw;
    }
    ui_->sound = [this](ui::UiSound s) {
        switch (s) {
        case ui::UiSound::Click: play(Sfx::Click); break;
        case ui::UiSound::Toggle: play(Sfx::Toggle); break;
        case ui::UiSound::Step: play(Sfx::Step); break;
        case ui::UiSound::Back: play(Sfx::Delete); break;
        }
    };

    auto idx = [](ScreenId id) { return static_cast<std::size_t>(id); };
    screens_[idx(ScreenId::Menu)] = std::make_unique<ui::MenuScreen>(*this);
    screens_[idx(ScreenId::Settings)] = std::make_unique<ui::SettingsScreen>(*this);
    screens_[idx(ScreenId::Game)] = std::make_unique<ui::GameScreen>(*this);
    screens_[idx(ScreenId::Result)] = std::make_unique<ui::ResultScreen>(*this);
    screens_[idx(ScreenId::Stats)] = std::make_unique<ui::StatsScreen>(*this);
    screens_[idx(ScreenId::Help)] = std::make_unique<ui::HelpScreen>(*this);
    screens_[idx(ScreenId::Menu)]->enter();
    lastTicks_ = SDL_GetTicks64();
}

App::~App() {
    // Members are destroyed in reverse order; the renderer/window must outlive Gfx and Ui.
    screens_ = {};
    ui_.reset();
    gfx_.reset();
    if (renderer_) SDL_DestroyRenderer(renderer_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_QuitSubSystem(SDL_INIT_VIDEO | SDL_INIT_EVENTS);
}

int App::run() {
    while (running_) {
        const Uint64 now = SDL_GetTicks64();
        const float dt = static_cast<float>(now - lastTicks_) / 1000.f;
        lastTicks_ = now;
        const bool ok = step(dt);
        if (!ok) break;
        // If vsync is unavailable, avoid spinning the CPU.
        if (SDL_GetTicks64() - now < 4) SDL_Delay(4);
    }
    return 0;
}

bool App::step(float dt) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: running_ = false; break;
        case SDL_KEYDOWN:
            if (e.key.keysym.sym == SDLK_F11 ||
                (e.key.keysym.sym == SDLK_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
                if (!e.key.repeat) toggleFullscreen();
                continue;  // do not forward to the UI
            }
            ui_->handleEvent(e);
            break;
        default: ui_->handleEvent(e); break;
        }
    }
    if (!running_) return false;

    gfx_->beginFrame();
    ui::Ui& ui = *ui_;
    ui.animations = options.animations;
    ui.beginFrame(dt);
    ui.lock = fadeDir_ != 0 && fade_ > 0.35f;

    mood_ += (moodTarget_ - mood_) * (1.f - std::exp(-3.f * dt));
    backdrop_.draw(*gfx_, ui.time, dt, options.animations, mood_);

    screens_[static_cast<std::size_t>(current_)]->frame(ui, dt);

    // Screen transition: quick fade through the background colour.
    if (fadeDir_ != 0) {
        fade_ += static_cast<float>(fadeDir_) * dt / 0.16f;
        if (fadeDir_ > 0 && fade_ >= 1.f) {
            fade_ = 1.f;
            switchTo(pending_);
            fadeDir_ = -1;
        } else if (fadeDir_ < 0 && fade_ <= 0.f) {
            fade_ = 0.f;
            fadeDir_ = 0;
        }
        gfx_->fillRect(gfx_->canvas(), ui::col::bg0.alpha(ui::easeInOut(fade_)));
    }
    ui.endFrame();
    gfx_->endFrame();
    SDL_RenderPresent(renderer_);
    return running_;
}

void App::switchTo(ScreenId id) {
    current_ = id;
    ui_->clearFocus();
    screens_[static_cast<std::size_t>(id)]->enter();
}

void App::goTo(ScreenId id) {
    if (!options.animations) {
        fadeDir_ = 0;
        fade_ = 0.f;
        switchTo(id);
        return;
    }
    if (fadeDir_ > 0) { pending_ = id; return; }  // retarget an in-flight transition
    pending_ = id;
    fadeDir_ = 1;
}

void App::startGame() {
    settings.normalize();
    game = std::make_unique<Game>(settings, options.hints, rng);
    reviewing_ = false;
    static_cast<ui::GameScreen&>(screen(ScreenId::Game)).reset();
    goTo(ScreenId::Game);
}

void App::reviewBoard() {
    if (!game) return;
    reviewing_ = true;
    goTo(ScreenId::Game);
}

void App::toggleFullscreen() {
    const bool fs = fullscreen();
    if (SDL_SetWindowFullscreen(window_, fs ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)
        SDL_Log("Fullscreen toggle failed: %s", SDL_GetError());
}

bool App::fullscreen() const {
    return (SDL_GetWindowFlags(window_) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0;
}

void App::play(Sfx s) {
    if (!options.sound) return;
    audio_.play(s, static_cast<float>(options.volumePercent) / 100.f);
}

}  // namespace bc
