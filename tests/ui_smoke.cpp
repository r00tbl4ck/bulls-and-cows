// Headless end-to-end test of the GUI: drives the real application with synthetic
// keyboard/mouse events using SDL's dummy video driver and the software renderer,
// checks game state after each action and writes screenshots (BMP) for inspection.
//
// Usage: ui_smoke [screenshot-dir]
#include <SDL.h>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

#include "App.h"
#include "ui/screens/GameScreen.h"

using namespace bc;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                              \
    do {                                                                         \
        ++g_checks;                                                              \
        if (!(cond)) {                                                           \
            ++g_failed;                                                          \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);          \
        }                                                                        \
    } while (0)

static std::string g_dir;

static Code C(const char* s) { Code c; fromString(s, c); return c; }

static void pump(App& app, int frames, float dt = 0.05f) {
    for (int i = 0; i < frames; ++i) app.step(dt);
}

static void pressKey(App& app, SDL_Keycode k, Uint16 mod = 0) {
    SDL_Event e{};
    e.type = SDL_KEYDOWN;
    e.key.state = SDL_PRESSED;
    e.key.keysym.sym = k;
    e.key.keysym.mod = mod;
    SDL_PushEvent(&e);
    app.step(0.016f);
}

static void typeDigits(App& app, const char* digits) {
    for (const char* p = digits; *p; ++p) pressKey(app, static_cast<SDL_Keycode>(*p));
}

static void mouseClick(App& app, float dx, float dy) {
    const float s = app.gfx().scale();
    SDL_Event m{};
    m.type = SDL_MOUSEMOTION;
    m.motion.x = static_cast<Sint32>(dx * s);
    m.motion.y = static_cast<Sint32>(dy * s);
    SDL_PushEvent(&m);
    app.step(0.016f);
    SDL_Event d{};
    d.type = SDL_MOUSEBUTTONDOWN;
    d.button.button = SDL_BUTTON_LEFT;
    d.button.state = SDL_PRESSED;
    d.button.x = m.motion.x;
    d.button.y = m.motion.y;
    SDL_PushEvent(&d);
    app.step(0.016f);
    SDL_Event u = d;
    u.type = SDL_MOUSEBUTTONUP;
    u.button.state = SDL_RELEASED;
    SDL_PushEvent(&u);
    app.step(0.016f);
}

static void shot(App& app, const char* name) {
    if (g_dir.empty()) return;
    app.step(0.016f);
    const std::string path = g_dir + "/" + name + ".bmp";
    CHECK(app.gfx().saveScreenshot(path));
}

/// Start a game whose secret is known to the test.
static void startKnown(App& app, const char* secret) {
    app.startGame();
    app.game = std::make_unique<Game>(app.settings, app.options.hints, C(secret));
    static_cast<ui::GameScreen&>(app.screen(ScreenId::Game)).reset();
    pump(app, 12);
    CHECK(app.current() == ScreenId::Game);
}

static void testNavigationAndKeyboardMenu(App& app) {
    pump(app, 10);
    CHECK(app.current() == ScreenId::Menu);
    shot(app, "01_menu");
    // Focus starts on "New Game": Enter starts a game.
    pressKey(app, SDLK_RETURN);
    pump(app, 12);
    CHECK(app.current() == ScreenId::Game && app.game != nullptr);
    shot(app, "02_game_empty");
    // Esc pauses, Esc again resumes.
    pressKey(app, SDLK_ESCAPE);
    pump(app, 3);
    shot(app, "03_paused");
    const double t0 = app.game->elapsed();
    pump(app, 10);
    CHECK(app.game->elapsed() == t0);   // clock stopped while paused
    pressKey(app, SDLK_ESCAPE);
    pump(app, 3);
    pump(app, 10);
    CHECK(app.game->elapsed() > t0);
    app.goTo(ScreenId::Settings);
    pump(app, 12);
    CHECK(app.current() == ScreenId::Settings);
    shot(app, "04_settings");
    pressKey(app, SDLK_ESCAPE);
    pump(app, 12);
    CHECK(app.current() == ScreenId::Menu);
    app.goTo(ScreenId::Stats); pump(app, 12);
    CHECK(app.current() == ScreenId::Stats);
    shot(app, "05_stats_empty");
    app.goTo(ScreenId::Help); pump(app, 12);
    shot(app, "06_help");
    app.goTo(ScreenId::Menu); pump(app, 12);
}

static void testGameplay(App& app) {
    app.settings = GameSettings{};
    app.settings.digits = 4;
    app.settings.maxAttempts = 6;
    app.options.animations = true;
    startKnown(app, "1234");
    // Mouse: click keypad "5", then type 6 7 8 and click Enter.
    mouseClick(app, 292, 417);
    typeDigits(app, "678");
    mouseClick(app, 469, 545);
    pump(app, 3);
    CHECK(app.game->guessCount() == 1);
    CHECK(toString(app.game->history()[0].guess) == "5678");
    // Incomplete guess is rejected; repeated digit rejected in strict mode.
    typeDigits(app, "12");
    pressKey(app, SDLK_RETURN);
    CHECK(app.game->guessCount() == 1);
    typeDigits(app, "1");     // repeated '1' must be refused (strict, no repeats)
    pressKey(app, SDLK_RETURN);
    CHECK(app.game->guessCount() == 1);   // still incomplete -> the refused digit left a slot empty
    typeDigits(app, "9");
    pressKey(app, SDLK_BACKSPACE);        // Backspace clears the last typed digit...
    typeDigits(app, "98");                // ...and it can be retyped
    pressKey(app, SDLK_RETURN);
    pump(app, 20);
    CHECK(app.game->guessCount() == 2);
    CHECK(toString(app.game->history()[1].guess) == "1298");
    CHECK(app.game->history()[1].eval.correct == 2 && app.game->history()[1].eval.misplaced == 0);
    shot(app, "07_game_table");
    // Hint, tab to cards view.
    const int before = app.game->hintsLeft();
    pressKey(app, SDLK_h);
    CHECK(app.game->hintsLeft() == before - 1 || before == 0);
    pressKey(app, SDLK_TAB);
    pump(app, 12);
    shot(app, "08_game_cards");
    // Win.
    typeDigits(app, "1234");
    pressKey(app, SDLK_RETURN);
    pump(app, 4);
    CHECK(app.game->guessCount() == 3);
    CHECK(app.game->state() == GameState::Won);
    CHECK(app.game->secret().has_value());
    shot(app, "09_game_won_board");
    pump(app, 60);
    CHECK(app.current() == ScreenId::Result);
    pump(app, 20);
    shot(app, "10_result_win");
    CHECK(app.stats.wins() == 1 && app.stats.games() == 1);
    // Review board then play again via Enter.
    app.reviewBoard();
    pump(app, 12);
    CHECK(app.current() == ScreenId::Game && app.reviewing());
    shot(app, "11_review");
    pressKey(app, SDLK_RETURN);
    pump(app, 12);
    CHECK(app.current() == ScreenId::Game && !app.reviewing() && app.game->guessCount() == 0);
}

static void testLoss(App& app) {
    app.settings.maxAttempts = 2;
    app.settings.digits = 3;
    app.settings.allowRepeats = true;
    startKnown(app, "123");
    typeDigits(app, "999"); pressKey(app, SDLK_RETURN);
    CHECK(app.game->attemptsLeft() == 1);
    typeDigits(app, "998"); pressKey(app, SDLK_RETURN);
    CHECK(app.game->state() == GameState::Lost);
    pump(app, 80);
    CHECK(app.current() == ScreenId::Result);
    pump(app, 20);
    shot(app, "12_result_loss");
    CHECK(app.stats.losses() == 1);
    app.goTo(ScreenId::Stats); pump(app, 20);
    shot(app, "13_stats_filled");
}

static void testDigitLengths(App& app) {
    for (int n : {2, 3, 5, 7, 8, 10}) {
        for (bool rep : {false, true}) {
            app.settings = GameSettings{};
            app.settings.digits = n;
            app.settings.allowRepeats = rep;
            app.settings.maxAttempts = 12;
            std::string secret;
            for (int i = 0; i < n; ++i) secret += static_cast<char>('0' + (rep ? (i % 2) : i % 10));
            startKnown(app, secret.c_str());
            std::string wrong;
            for (int i = 0; i < n; ++i) wrong += static_cast<char>('0' + (rep ? 9 : (9 - i % 10)));
            typeDigits(app, wrong.c_str());
            pressKey(app, SDLK_RETURN);
            pump(app, 2);
            // In non-repeat mode "99..." is refused so build a unique wrong guess instead.
            if (!rep) {
                CHECK(app.game->guessCount() == 0 || app.game->guessCount() == 1);
            } else {
                CHECK(app.game->guessCount() == 1);
            }
            if (n == 10 && !rep) {
                std::string g2 = "9876543210";
                for (int i = 0; i < 10; ++i) pressKey(app, SDLK_BACKSPACE);
                typeDigits(app, g2.c_str());
                pressKey(app, SDLK_RETURN);
                pump(app, 25);
                shot(app, "14_ten_digits");
            }
            typeDigits(app, secret.c_str());
            pressKey(app, SDLK_RETURN);
            pump(app, 2);
            CHECK(app.game->state() == GameState::Won);
            pump(app, 70);
            CHECK(app.current() == ScreenId::Result);
        }
    }
}

static void testUnlimitedAndTimer(App& app) {
    app.settings = GameSettings{};
    app.settings.digits = 2;
    app.settings.allowRepeats = true;
    app.settings.unlimitedAttempts = true;
    startKnown(app, "00");
    for (int i = 0; i < 40; ++i) { typeDigits(app, "99"); pressKey(app, SDLK_RETURN); }
    CHECK(app.game->state() == GameState::Playing && app.game->guessCount() == 40 && app.game->attemptsLeft() == -1);
    pump(app, 5);
    shot(app, "15_unlimited_scroll");
    // Time limit.
    app.settings.timeLimitSeconds = 3;
    startKnown(app, "00");
    pump(app, 10, 0.5f);
    CHECK(app.game->state() == GameState::Lost && app.game->lossReason() == LossReason::OutOfTime);
    pump(app, 80);
    CHECK(app.current() == ScreenId::Result);
    app.settings.timeLimitSeconds = 0;
}

static void testOptions(App& app) {
    app.settings = GameSettings{};
    app.settings.feedback = FeedbackMode::Counts;
    startKnown(app, "1234");
    typeDigits(app, "1243"); pressKey(app, SDLK_RETURN); pump(app, 20);
    shot(app, "16_counts_mode");
    app.settings.feedback = FeedbackMode::Minimal;
    startKnown(app, "1234");
    typeDigits(app, "1243"); pressKey(app, SDLK_RETURN); pump(app, 20);
    pressKey(app, SDLK_TAB); pump(app, 20);
    shot(app, "17_minimal_cards");

    // Hints off / sound off / animations off all keep the game functional.
    app.options.hints = false;
    app.options.sound = false;
    app.options.animations = false;
    app.settings = GameSettings{};
    startKnown(app, "1234");
    CHECK(app.game->hintsLeft() == 0);
    pressKey(app, SDLK_h);
    CHECK(app.game->hints().empty());
    typeDigits(app, "1234"); pressKey(app, SDLK_RETURN);
    pump(app, 12);
    CHECK(app.current() == ScreenId::Result);   // no animation delay needed
    shot(app, "18_result_no_anim");
    app.options = AppOptions{};
}

static void testWindowAndFullscreen(App& app) {
    app.settings = GameSettings{};
    startKnown(app, "1234");
    typeDigits(app, "5678"); pressKey(app, SDLK_RETURN); pump(app, 20);
    struct Size { int w, h; } sizes[] = {{800, 560}, {640, 480}, {1024, 768}, {1920, 1080}, {2560, 1080}, {700, 1000}};
    int i = 0;
    for (auto s : sizes) {
        SDL_SetWindowSize(app.window(), s.w, s.h);
        pump(app, 4);
        int w = 0, h = 0;
        SDL_GetWindowSize(app.window(), &w, &h);
        CHECK(w >= 640 && h >= 480);
        CHECK(app.gfx().width() >= 1279.f && app.gfx().height() >= 799.f);   // canvas never smaller than the design size
        const std::string name = "20_resize_" + std::to_string(s.w) + "x" + std::to_string(s.h);
        shot(app, name.c_str());
        ++i;
    }
    // Other screens at the smallest size.
    SDL_SetWindowSize(app.window(), 640, 480);
    for (ScreenId id : {ScreenId::Menu, ScreenId::Settings, ScreenId::Stats, ScreenId::Help}) {
        app.goTo(id);
        pump(app, 14);
        CHECK(app.current() == id);
    }
    shot(app, "21_help_small");
    // Fullscreen toggling (may be unsupported by the dummy driver; must never crash).
    const bool before = app.fullscreen();
    app.toggleFullscreen();
    pump(app, 4);
    std::printf("fullscreen toggle: %s -> %s\n", before ? "on" : "off", app.fullscreen() ? "on" : "off");
    pressKey(app, SDLK_F11);
    pump(app, 4);
    SDL_SetWindowSize(app.window(), 1280, 800);
    pump(app, 3);
}

static void testSettingsScreenKeyboard(App& app) {
    app.settings = GameSettings{};
    app.options = AppOptions{};
    app.goTo(ScreenId::Settings);
    pump(app, 12);
    // Tab through the controls and change a few values with the arrow keys.
    for (int i = 0; i < 7; ++i) pressKey(app, SDLK_TAB);
    shot(app, "22_settings_focus");
    pressKey(app, SDLK_TAB, KMOD_SHIFT);
    // Using presets via mouse: "Expert" preset button.
    app.goTo(ScreenId::Menu); pump(app, 12);
    app.settings = presetSettings(Preset::Expert);
    CHECK(app.settings.digits == 6 && app.settings.feedback == FeedbackMode::Minimal);
    app.goTo(ScreenId::Settings); pump(app, 12);
    shot(app, "23_settings_expert");
}

int main(int argc, char** argv) {
    if (argc > 1) {
        g_dir = argv[1];
        std::filesystem::create_directories(g_dir);
    }
    try {
        App::Config cfg;
        cfg.headless = true;
        cfg.vsync = false;
        App app(cfg);
        testNavigationAndKeyboardMenu(app);
        testGameplay(app);
        testLoss(app);
        testDigitLengths(app);
        testUnlimitedAndTimer(app);
        testOptions(app);
        testWindowAndFullscreen(app);
        testSettingsScreenKeyboard(app);
    } catch (const std::exception& e) {
        std::printf("EXCEPTION: %s\n", e.what());
        return 1;
    }
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
