#pragma once
// Application shell: window, main loop, screen management and the state shared
// between screens (current rules, options, running game and session statistics).
// Nothing in here is persisted - everything is reset when the process exits.
#include <SDL.h>

#include <array>
#include <memory>
#include <string>

#include "audio/Audio.h"
#include "core/Code.h"
#include "core/Game.h"
#include "core/Settings.h"
#include "ui/Backdrop.h"
#include "ui/Gfx.h"
#include "ui/Screen.h"
#include "ui/Ui.h"

namespace bc {

enum class ScreenId { Menu, Settings, Game, Result, Stats, Help, Count };

class App {
public:
    struct Config {
        int width = 1280, height = 800;
        bool headless = false;  ///< Use the software renderer (for automated UI tests).
        bool vsync = true;
    };

    explicit App(const Config& cfg);
    ~App();
    App(const App&) = delete;
    App& operator=(const App&) = delete;

    /// Run until the user quits.
    int run();
    /// One iteration of the main loop (events + frame). Returns false once quit was requested.
    /// Public so tests can drive the application deterministically.
    bool step(float dt);

    // --- Shared state ---
    GameSettings settings;
    AppOptions options;
    SessionStats stats;
    CodeGenerator rng;
    std::unique_ptr<Game> game;

    // --- Navigation / actions used by the screens ---
    void goTo(ScreenId id);
    ScreenId current() const { return current_; }
    bool transitioning() const { return fadeDir_ != 0; }
    /// Create a fresh game from the current settings and open the gameplay screen.
    void startGame();
    /// Re-open the board of the game that just ended (read-only).
    void reviewBoard();
    bool reviewing() const { return reviewing_; }
    void toggleFullscreen();
    bool fullscreen() const;
    void quit() { running_ = false; }
    void play(Sfx s);
    /// Backdrop colour mood: -1 loss, 0 neutral, +1 win.
    void setMood(float m) { moodTarget_ = m; }

    AudioEngine& audio() { return audio_; }
    ui::Ui& ui() { return *ui_; }
    ui::Gfx& gfx() { return *gfx_; }
    ui::Screen& screen(ScreenId id) { return *screens_[static_cast<std::size_t>(id)]; }
    SDL_Window* window() const { return window_; }

private:
    void switchTo(ScreenId id);

    SDL_Window* window_ = nullptr;
    SDL_Renderer* renderer_ = nullptr;
    std::unique_ptr<ui::Gfx> gfx_;
    std::unique_ptr<ui::Ui> ui_;
    AudioEngine audio_;
    ui::Backdrop backdrop_;
    std::array<std::unique_ptr<ui::Screen>, static_cast<std::size_t>(ScreenId::Count)> screens_;
    ScreenId current_ = ScreenId::Menu, pending_ = ScreenId::Menu;
    bool running_ = true, reviewing_ = false;
    float fade_ = 0.f;  ///< 0 = transparent, 1 = fully covered.
    int fadeDir_ = 0;
    float mood_ = 0.f, moodTarget_ = 0.f;
    Uint64 lastTicks_ = 0;
};

}  // namespace bc
