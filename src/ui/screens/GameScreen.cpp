#include "GameScreen.h"

#include <algorithm>
#include <cmath>

#include "../../App.h"

namespace bc::ui {

namespace {
constexpr float kMargin = 32.f;
constexpr float kLeftW = 520.f;
constexpr float kRowH = 58.f;
constexpr float kCardH = 128.f;
constexpr float kCardGap = 14.f;

const SDL_Keycode kDigitKeys[10] = {SDLK_0, SDLK_1, SDLK_2, SDLK_3, SDLK_4, SDLK_5, SDLK_6, SDLK_7, SDLK_8, SDLK_9};
const SDL_Keycode kPadKeys[10] = {SDLK_KP_0, SDLK_KP_1, SDLK_KP_2, SDLK_KP_3, SDLK_KP_4,
                                  SDLK_KP_5, SDLK_KP_6, SDLK_KP_7, SDLK_KP_8, SDLK_KP_9};
}  // namespace

Game& GameScreen::game() { return *app_.game; }
const Game& GameScreen::game() const { return *app_.game; }

void GameScreen::reset() {
    const int n = app_.game ? app_.game->rules().digits : 4;
    slots_.assign(static_cast<std::size_t>(n), -1);
    popAt_.assign(static_cast<std::size_t>(n), -10.0);
    keyFlash_.fill(-10.0);
    cursor_ = 0;
    shakeAt_ = msgAt_ = finishedAt_ = -10;
    msg_.clear();
    cardsView_ = app_.options.cardsView;
    scroll_ = scrollTarget_ = 0.f;
    scrollToEnd_ = true;
    rowBorn_.clear();
    pendingReveals_.clear();
    paused_ = recorded_ = false;
    finishTimer_ = 0.f;
    lastWarnSecond_ = -1;
}

void GameScreen::enter() {
    app_.setMood(0.f);
    if (!app_.game) { app_.goTo(ScreenId::Menu); return; }
    paused_ = false;
    if (app_.reviewing()) { scrollToEnd_ = true; }
    // Rows that exist already (e.g. when reviewing) are shown fully revealed.
    while (rowBorn_.size() < app_.game->history().size()) rowBorn_.push_back(-10.0);
}

bool GameScreen::slotsFull() const {
    return std::none_of(slots_.begin(), slots_.end(), [](int d) { return d < 0; });
}

int GameScreen::firstEmpty(int from) const {
    const int n = static_cast<int>(slots_.size());
    for (int k = 0; k < n; ++k) {
        const int i = (from + k) % n;
        if (slots_[static_cast<std::size_t>(i)] < 0) return i;
    }
    return -1;
}

void GameScreen::setMessage(const std::string& text, Color color, double now) {
    msg_ = text;
    msgColor_ = color;
    msgAt_ = now;
}

// --- Actions ----------------------------------------------------------------

void GameScreen::typeDigit(Ui& ui, int digit) {
    if (game().finished()) return;
    keyFlash_[static_cast<std::size_t>(digit)] = ui.time;
    const auto& rules = game().rules();
    if (rules.strictGuesses && !rules.allowRepeats) {
        for (std::size_t i = 0; i < slots_.size(); ++i) {
            if (static_cast<int>(i) != cursor_ && slots_[i] == digit) {
                setMessage("No repeated digits in this mode.", col::warn, ui.time);
                shakeAt_ = ui.time;
                app_.play(Sfx::Error);
                return;
            }
        }
    }
    const auto c = static_cast<std::size_t>(cursor_);
    slots_[c] = digit;
    popAt_[c] = ui.time;
    msg_.clear();
    const int next = firstEmpty(cursor_ + 1);
    if (next >= 0) cursor_ = next;
    app_.play(Sfx::Key);
}

void GameScreen::backspace(Ui& ui) {
    if (game().finished()) return;
    (void)ui;
    const auto c = static_cast<std::size_t>(cursor_);
    if (slots_[c] >= 0) {
        slots_[c] = -1;
    } else if (cursor_ > 0) {
        --cursor_;
        slots_[static_cast<std::size_t>(cursor_)] = -1;
    }
    msg_.clear();
    app_.play(Sfx::Delete);
}

void GameScreen::submit(Ui& ui) {
    if (game().finished()) return;
    Code guess;
    for (int d : slots_) {
        if (d < 0) {
            const int missing = static_cast<int>(std::count(slots_.begin(), slots_.end(), -1));
            setMessage(missing == 1 ? "One digit missing." : std::to_string(missing) + " digits missing.", col::warn, ui.time);
            shakeAt_ = ui.time;
            app_.play(Sfx::Error);
            return;
        }
        guess.push_back(static_cast<std::uint8_t>(d));
    }
    const auto res = game().submit(guess);
    if (res.error != GuessError::None) {
        setMessage(guessErrorMessage(res.error, game().rules().digits), col::bad, ui.time);
        shakeAt_ = ui.time;
        app_.play(Sfx::Error);
        return;
    }
    rowBorn_.push_back(ui.time);
    for (int i = 0; i < game().rules().digits; ++i) pendingReveals_.push_back(ui.time + 0.09 * i + 0.17);
    std::fill(slots_.begin(), slots_.end(), -1);
    cursor_ = 0;
    msg_.clear();
    scrollToEnd_ = true;
    app_.play(Sfx::Submit);
    if (game().finished()) onFinished(ui);
}

void GameScreen::useHint(Ui& ui) {
    if (game().finished()) return;
    if (!game().hintsEnabled()) {
        setMessage("Hints are turned off in the settings.", col::textDim, ui.time);
        return;
    }
    const auto h = game().requestHint();
    if (h) {
        setMessage("Hint: " + h->text(), col::accent, ui.time);
        app_.play(Sfx::Hint);
    } else {
        setMessage(game().hintsLeft() == 0 ? "No hints left." : "Nothing more to reveal.", col::warn, ui.time);
        app_.play(Sfx::Error);
    }
}

void GameScreen::onFinished(Ui& ui) {
    if (recorded_) return;
    recorded_ = true;
    app_.stats.record(game());
    finishedAt_ = ui.time;
    const bool won = game().state() == GameState::Won;
    const float reveal = static_cast<float>(0.5 + 0.09 * game().rules().digits);
    finishTimer_ = app_.options.animations ? (won ? 1.0f : 1.1f) + reveal : 0.25f;
}

// --- Frame ------------------------------------------------------------------

void GameScreen::frame(Ui& ui, float dt) {
    if (!app_.game) { app_.goTo(ScreenId::Menu); return; }
    Gfx& g = ui.gfx;
    const bool reviewing = app_.reviewing();
    ui.focusEnabled = false;

    // Timer and end-of-game handling.
    if (!paused_ && !game().finished() && !app_.transitioning()) {
        game().tick(static_cast<double>(dt));
        if (game().timeLeft() >= 0 && game().timeLeft() <= 10.0) {
            const int sec = static_cast<int>(std::ceil(game().timeLeft()));
            if (sec != lastWarnSecond_) { lastWarnSecond_ = sec; app_.play(Sfx::Warning); }
        }
        if (game().finished()) onFinished(ui);
    }
    if (game().finished() && !reviewing && !paused_) {
        finishTimer_ -= dt;
        if (finishTimer_ <= 0.f && !app_.transitioning()) app_.goTo(ScreenId::Result);
    }
    // Staggered reveal ticks.
    for (auto it = pendingReveals_.begin(); it != pendingReveals_.end();) {
        if (ui.time >= *it) { app_.play(Sfx::Reveal); it = pendingReveals_.erase(it); } else ++it;
    }

    const float W = g.width(), H = g.height();
    const float cw = std::min(W, 1900.f);
    const float x0 = (W - cw) * 0.5f + kMargin;
    const float x1 = (W - cw) * 0.5f + cw - kMargin;
    const float leftW = kLeftW;
    const Rect header{x0, 20, x1 - x0, 56};
    const Rect chips{x0, 92, leftW, 66};
    const Rect inputPanel{x0, 172, leftW, 152};
    const Rect keypad{x0, 336, leftW, 4 * 54.f + 3 * 10.f};
    const float hintsTop = keypad.bottom() + 14.f;
    const Rect hints{x0, hintsTop, leftW, std::max(110.f, H - 24.f - hintsTop)};
    const Rect finishedPanel{x0, 172, leftW, std::max(300.f, H - 24.f - 172.f)};
    const Rect history{x0 + leftW + 24.f, 92, x1 - (x0 + leftW + 24.f), H - 24.f - 92.f};

    ui.blocked = paused_;
    if (!ui.blocked && !game().finished()) {
        for (int d = 0; d < 10; ++d)
            if (ui.key(kDigitKeys[d]) | ui.key(kPadKeys[d])) typeDigit(ui, d);
        if (ui.key(SDLK_BACKSPACE)) backspace(ui);
        if (ui.key(SDLK_DELETE)) {
            slots_[static_cast<std::size_t>(cursor_)] = -1;
            app_.play(Sfx::Delete);
        }
        if (ui.key(SDLK_RETURN) | ui.key(SDLK_KP_ENTER)) submit(ui);
        if (ui.key(SDLK_LEFT)) cursor_ = (cursor_ + static_cast<int>(slots_.size()) - 1) % static_cast<int>(slots_.size());
        if (ui.key(SDLK_RIGHT)) cursor_ = (cursor_ + 1) % static_cast<int>(slots_.size());
        if (ui.key(SDLK_h)) useHint(ui);
    } else if (!ui.blocked && game().finished() && reviewing) {
        if (ui.key(SDLK_RETURN) | ui.key(SDLK_KP_ENTER)) app_.startGame();
    }
    if (!ui.blocked && ui.key(SDLK_TAB)) {
        cardsView_ = !cardsView_;
        scrollToEnd_ = true;
        app_.play(Sfx::Step);
    }

    drawHeader(ui, header);
    drawChips(ui, chips);
    if (game().finished()) {
        drawFinished(ui, finishedPanel);
    } else {
        drawInput(ui, inputPanel);
        drawKeypad(ui, keypad);
        drawHints(ui, hints);
    }
    drawHistory(ui, history);

    ui.blocked = false;
    if (paused_) drawPause(ui);
}

// --- Header & chips ---------------------------------------------------------

void GameScreen::drawHeader(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    const bool over = game().finished();
    if (ui.button("game.menu", {a.x, a.y + 6, 124, 44}, "Menu", ButtonStyle::Secondary)) {
        if (over) app_.goTo(ScreenId::Menu);
        else { paused_ = true; app_.play(Sfx::Click); }
    }
    if (!over && !paused_ && ui.key(SDLK_ESCAPE)) paused_ = true;
    else if (over && ui.key(SDLK_ESCAPE)) app_.goTo(app_.reviewing() ? ScreenId::Result : ScreenId::Menu);
    g.textSpaced("BULLS & COWS", a.cx(), a.y + 18, FontId::Bold, 24, 4.f, col::text, Align::Center);
    g.text(game().rules().summary(), a.cx(), a.y + 44, FontId::Regular, 14, col::textDim, Align::Center);
    const std::string fs = app_.fullscreen() ? "Windowed" : "Fullscreen";
    if (ui.button("game.fs", {a.right() - 150, a.y + 6, 150, 44}, fs, ButtonStyle::Ghost, true, 16))
        app_.toggleFullscreen();
}

void GameScreen::drawChips(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    const float gap = 10.f;
    const float w = (a.w - 3 * gap) / 4.f;
    const Game& gm = game();

    auto chip = [&](int i, const char* label, const std::string& value, Color vc, bool mono = true) {
        const Rect r{a.x + static_cast<float>(i) * (w + gap), a.y, w, a.h};
        ui.panel(r, 14.f, col::panel, col::border, false);
        g.textSpaced(label, r.x + 14, r.y + 18, FontId::Bold, 11, 1.4f, col::textFaint);
        g.text(value, r.x + 14, r.y + 44, mono ? FontId::Mono : FontId::Bold, g.fitSize(value, FontId::Mono, 28, w - 28), vc);
    };
    const int left = gm.attemptsLeft();
    Color lc = col::text;
    if (left >= 0 && left <= 2) lc = left <= 1 ? col::bad : col::warn;
    chip(0, "ATTEMPTS LEFT", left < 0 ? "\xE2\x88\x9E" : std::to_string(left), lc);
    chip(1, "GUESSES", std::to_string(gm.guessCount()), col::text);
    if (gm.rules().timeLimitSeconds > 0) {
        const int sec = static_cast<int>(std::ceil(gm.timeLeft()));
        chip(2, "TIME LEFT", formatDuration(sec), sec <= 10 ? col::bad : (sec <= 30 ? col::warn : col::text));
    } else {
        chip(2, "TIME", formatDuration(static_cast<int>(gm.elapsed())), col::text);
    }
    if (!gm.hintsEnabled()) chip(3, "HINTS", "off", col::textFaint);
    else chip(3, "HINTS LEFT", std::to_string(gm.hintsLeft()), gm.hintsLeft() > 0 ? col::accent : col::textFaint);
}

// --- Input ------------------------------------------------------------------

void GameScreen::drawInput(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    ui.panel(a, 18.f);
    drawSectionLabel(g, "YOUR GUESS", a.x + 22, a.y + 22);
    const int n = static_cast<int>(slots_.size());
    const float gap = n <= 6 ? 12.f : 7.f;
    const float tw = std::min(80.f, (a.w - 44.f - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
    const float th = std::clamp(tw * 1.2f, 48.f, 74.f);
    const float totalW = tw * static_cast<float>(n) + gap * static_cast<float>(n - 1);
    float shake = 0.f;
    const double sAge = ui.time - shakeAt_;
    if (app_.options.animations && sAge < 0.5) shake = static_cast<float>(std::sin(sAge * 55.0) * 9.0 * std::exp(-sAge * 7.0));
    const float sx = a.cx() - totalW * 0.5f + shake;
    const float sy = a.y + 40.f;
    for (int i = 0; i < n; ++i) {
        const auto ci = static_cast<std::size_t>(i);
        const Rect r{sx + static_cast<float>(i) * (tw + gap), sy, tw, th};
        TileOptions o;
        o.digit = slots_[ci];
        o.kind = o.digit >= 0 ? TileKind::Entry : TileKind::Empty;
        o.active = i == cursor_;
        o.caret = o.active;
        o.showMarker = false;
        const double age = ui.time - popAt_[ci];
        if (app_.options.animations && age < 0.22) {
            const float p = 1.f + 0.18f * (1.f - easeOutCubic(static_cast<float>(age / 0.22)));
            o.scaleX = o.scaleY = p;
        }
        drawTile(ui, r, o);
        if (ui.hit(r) && ui.in.pressed) { cursor_ = i; app_.play(Sfx::Step); }
    }
    // Status line.
    std::string line;
    Color lc = col::textDim;
    if (!msg_.empty() && ui.time - msgAt_ < 4.0) {
        line = msg_;
        lc = msgColor_;
    } else {
        const int missing = static_cast<int>(std::count(slots_.begin(), slots_.end(), -1));
        if (missing == 0) { line = "Press Enter to submit"; lc = col::accent; }
        else line = "Type " + std::to_string(missing) + (missing == 1 ? " more digit" : " more digits") + " (0-9)";
    }
    g.text(line, a.cx(), a.bottom() - 20, FontId::Regular, 16, lc, Align::Center);
}

void GameScreen::drawKeypad(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    const float gap = 10.f, kh = 54.f;
    const float kw = (a.w - 2 * gap) / 3.f;
    auto cell = [&](int col, int row) { return Rect{a.x + static_cast<float>(col) * (kw + gap), a.y + static_cast<float>(row) * (kh + gap), kw, kh}; };
    for (int d = 1; d <= 9; ++d) {
        const Rect r = cell((d - 1) % 3, (d - 1) / 3);
        const std::string id = "pad." + std::to_string(d);
        if (ui.button(id.c_str(), r, std::to_string(d), ButtonStyle::Secondary, true, 24)) typeDigit(ui, d);
        const double age = ui.time - keyFlash_[static_cast<std::size_t>(d)];
        if (age < 0.25) g.strokeRRect(r, 14.f, 2.f, col::accent.alpha(static_cast<float>(1.0 - age / 0.25)));
    }
    if (ui.button("pad.del", cell(0, 3), "Delete", ButtonStyle::Secondary, true, 18)) backspace(ui);
    const Rect r0 = cell(1, 3);
    if (ui.button("pad.0", r0, "0", ButtonStyle::Secondary, true, 24)) typeDigit(ui, 0);
    {
        const double age = ui.time - keyFlash_[0];
        if (age < 0.25) g.strokeRRect(r0, 14.f, 2.f, col::accent.alpha(static_cast<float>(1.0 - age / 0.25)));
    }
    if (ui.button("pad.enter", cell(2, 3), "Enter", ButtonStyle::Primary, true, 20)) submit(ui);
}

// --- Hints ------------------------------------------------------------------

void GameScreen::drawHints(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    ui.panel(a, 18.f);
    drawSectionLabel(g, "HINTS", a.x + 22, a.y + 26);
    const Game& gm = game();
    if (!gm.hintsEnabled() || gm.rules().hintsPerGame == 0) {
        g.text(gm.hintsEnabled() ? "This difficulty has no hints." : "Hints are turned off in the settings.",
               a.x + 22, a.y + 62, FontId::Regular, 15, col::textDim);
        return;
    }
    const std::string label = "Reveal a hint  (" + std::to_string(gm.hintsLeft()) + " left)";
    if (ui.button("game.hint", {a.right() - 240, a.y + 10, 220, 38}, label, ButtonStyle::Secondary, gm.hintsLeft() > 0, 15))
        useHint(ui);
    float y = a.y + 66;
    if (gm.hints().empty())
        g.text("Hints reveal a fact about the code.", a.x + 22, y, FontId::Regular, 15, col::textFaint);
    for (const auto& h : gm.hints()) {
        if (y > a.bottom() - 12) break;
        g.fillRRect({a.x + 22, y - 4, 8, 8}, 4.f, col::accent);
        g.text(h.text(), a.x + 42, y, FontId::Regular, 16, col::text);
        y += 22;
    }
}

// --- Finished state ---------------------------------------------------------

void GameScreen::drawFinished(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    const bool won = game().state() == GameState::Won;
    const Color accent = won ? col::good : col::bad;
    ui.panel(a, 18.f);
    g.glow(a, 18.f, 24.f, accent.alpha(0.18f));
    drawSectionLabel(g, "THE SECRET CODE", a.x + 22, a.y + 26, accent);
    const Code secret = *game().secret();
    const int n = static_cast<int>(secret.size());
    const float gap = n <= 6 ? 12.f : 7.f;
    const float tw = std::min(76.f, (a.w - 44.f - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
    const float th = std::clamp(tw * 1.2f, 52.f, 88.f);
    const float sx = a.cx() - (tw * static_cast<float>(n) + gap * static_cast<float>(n - 1)) * 0.5f;
    for (int i = 0; i < n; ++i) {
        const double age = ui.time - finishedAt_ - 0.12 * i;
        float sy = 1.f;
        bool shown = true;
        if (app_.options.animations && age < 0.4) {
            if (age < 0) shown = false;
            else if (age < 0.2) { sy = 1.f - static_cast<float>(age / 0.2); shown = false; }
            else sy = static_cast<float>((age - 0.2) / 0.2);
        }
        TileOptions o;
        o.kind = won ? TileKind::SecretWin : TileKind::SecretLoss;
        o.digit = shown ? secret[static_cast<std::size_t>(i)] : -1;
        o.scaleY = std::max(0.05f, sy);
        o.showMarker = false;
        drawTile(ui, {sx + static_cast<float>(i) * (tw + gap), a.y + 52, tw, th}, o);
    }
    float y = a.y + 52 + th + 36;
    std::string head, sub;
    if (won) {
        head = "Code cracked!";
        sub = "Solved in " + std::to_string(game().guessCount()) + (game().guessCount() == 1 ? " guess" : " guesses") + " \xC2\xB7 " +
              formatDuration(static_cast<int>(game().elapsed()));
    } else {
        head = game().lossReason() == LossReason::OutOfTime ? "Time's up" : "Out of attempts";
        sub = "Better luck next round.";
    }
    g.text(head, a.cx(), y, FontId::Bold, 30, accent, Align::Center);
    g.text(sub, a.cx(), y + 34, FontId::Regular, 17, col::textDim, Align::Center);
    y += 62;
    {   // quick recap chips
        const float cwid = (a.w - 44.f - 2 * 10.f) / 3.f;
        const std::string vals[3] = {std::to_string(game().guessCount()), formatDuration(static_cast<int>(game().elapsed())),
                                     std::to_string(game().hints().size())};
        const char* labs[3] = {"GUESSES", "TIME", "HINTS USED"};
        for (int i = 0; i < 3; ++i) {
            const Rect r{a.x + 22 + static_cast<float>(i) * (cwid + 10), y, cwid, 62};
            g.fillRRect(r, 12.f, col::panel2.alpha(0.8f));
            g.textSpaced(labs[i], r.cx(), r.y + 17, FontId::Bold, 10, 1.3f, col::textFaint, Align::Center);
            g.text(vals[i], r.cx(), r.y + 42, FontId::Mono, 22, col::text, Align::Center);
        }
        y += 82;
    }
    const float bw = a.w - 44.f;
    if (ui.button("fin.again", {a.x + 22, y, bw, 52}, "Play again", ButtonStyle::Primary, true, 20)) app_.startGame();
    y += 64;
    if (ui.button("fin.result", {a.x + 22, y, (bw - 12) / 2, 48}, "Results", ButtonStyle::Secondary, true, 17)) app_.goTo(ScreenId::Result);
    if (ui.button("fin.menu", {a.x + 22 + (bw + 12) / 2, y, (bw - 12) / 2, 48}, "Main menu", ButtonStyle::Secondary, true, 17))
        app_.goTo(ScreenId::Menu);
}

// --- History ----------------------------------------------------------------

float GameScreen::tileWidthFor(float available, int n, float maxW, float gap) {
    return std::clamp((available - gap * static_cast<float>(n - 1)) / static_cast<float>(n), 16.f, maxW);
}

GameScreen::TileVisual GameScreen::visualFor(const Ui& ui, const GuessRecord& rec, double born, int i) const {
    if (app_.game->rules().feedback != FeedbackMode::Full) return {TileKind::Neutral, 1.f, 0.f};
    const TileKind fin = tileKindFor(rec.eval.perDigit[static_cast<std::size_t>(i)]);
    if (!app_.options.animations) return {fin, 1.f, 1.f};
    const double t = (ui.time - born - 0.09 * i) / 0.34;
    if (t >= 1.0) return {fin, 1.f, 1.f};
    if (t < 0.0) return {TileKind::Neutral, 1.f, 0.f};
    if (t < 0.5) return {TileKind::Neutral, static_cast<float>(1.0 - 2.0 * t), 0.f};
    return {fin, static_cast<float>(2.0 * (t - 0.5)), static_cast<float>(2.0 * (t - 0.5))};
}

float GameScreen::updateScroll(Ui& ui, Rect wheelArea, float viewH, float contentH) {
    const float maxScroll = std::max(0.f, contentH - viewH);
    if (scrollToEnd_) { scrollTarget_ = maxScroll; scrollToEnd_ = false; }
    scrollTarget_ -= ui.wheelIn(wheelArea) * 64.f;
    if (!ui.blocked) {
        if (ui.key(SDLK_PAGEUP)) scrollTarget_ -= viewH * 0.8f;
        if (ui.key(SDLK_PAGEDOWN)) scrollTarget_ += viewH * 0.8f;
        if (ui.key(SDLK_HOME)) scrollTarget_ = 0.f;
        if (ui.key(SDLK_END)) scrollTarget_ = maxScroll;
    }
    scrollTarget_ = std::clamp(scrollTarget_, 0.f, maxScroll);
    scroll_ = std::clamp(ui.approach(scroll_, scrollTarget_, 14.f), 0.f, maxScroll);
    if (std::fabs(scroll_ - scrollTarget_) < 0.3f) scroll_ = scrollTarget_;
    return scroll_;
}

void GameScreen::drawScrollbar(Ui& ui, Rect view, float contentH) const {
    if (contentH <= view.h + 1.f) return;
    const float trackH = view.h - 8.f;
    const float thumbH = std::max(36.f, trackH * view.h / contentH);
    const float t = scroll_ / (contentH - view.h);
    ui.gfx.fillRRect({view.right() - 6.f, view.y + 4.f + (trackH - thumbH) * t, 4.f, thumbH}, 2.f, col::textFaint.alpha(0.7f));
}

void GameScreen::drawLegend(Ui& ui, float x, float y) {
    Gfx& g = ui.gfx;
    struct Item { DigitStatus s; const char* label; };
    std::vector<Item> items{{DigitStatus::Correct, "Right digit, right place"}};
    if (game().rules().feedback != FeedbackMode::Minimal) {
        items.push_back({DigitStatus::Misplaced, "Right digit, wrong place"});
        items.push_back({DigitStatus::Absent, "Not in the code"});
    }
    for (const auto& it : items) {
        drawMarker(g, x + 7, y, 11.f, it.s, statusColor(it.s));
        g.text(it.label, x + 22, y, FontId::Regular, 14, col::textDim);
        x += 34.f + g.measure(it.label, FontId::Regular, 14).x;
    }
}

void GameScreen::drawHistory(Ui& ui, Rect a) {
    Gfx& g = ui.gfx;
    ui.panel(a, 18.f);
    drawSectionLabel(g, "GUESS HISTORY", a.x + 22, a.y + 32);
    int idx = cardsView_ ? 1 : 0;
    if (ui.segmented("hist.view", {a.right() - 22 - 210, a.y + 12, 210, 40}, {"Table", "Cards"}, idx)) {
        cardsView_ = idx == 1;
        scrollToEnd_ = true;
    }
    drawLegend(ui, a.x + 22, a.y + 76);
    const Rect view{a.x + 16, a.y + 104, a.w - 32, a.h - 118};
    if (game().history().empty()) {
        g.fillRRect(view.inset(0, 0), 14.f, Color(0, 0, 0, 40));
        g.text("No guesses yet", view.cx(), view.cy() - 14, FontId::Bold, 22, col::textDim, Align::Center);
        g.text("Type a " + std::to_string(game().rules().digits) + "-digit code and press Enter.", view.cx(), view.cy() + 18,
               FontId::Regular, 16, col::textFaint, Align::Center);
        return;
    }
    if (cardsView_) drawCards(ui, view);
    else drawTable(ui, view);
}

void GameScreen::drawTable(Ui& ui, Rect view) {
    Gfx& g = ui.gfx;
    const auto& hist = game().history();
    const int n = game().rules().digits;
    const FeedbackMode mode = game().rules().feedback;
    const float colW = 78.f;
    const float cAbs = view.right() - 14.f - colW * 0.5f, cMis = cAbs - colW, cCor = cMis - colW;
    const Rect head{view.x, view.y, view.w, 28};
    g.textSpaced("#", view.x + 28, head.cy(), FontId::Bold, 12, 1.5f, col::textFaint, Align::Center);
    g.textSpaced("GUESS", view.x + 62, head.cy(), FontId::Bold, 12, 1.5f, col::textFaint);
    g.textSpaced("CORRECT", cCor, head.cy(), FontId::Bold, 11, 0.8f, col::good.alpha(0.8f), Align::Center);
    if (mode != FeedbackMode::Minimal) {
        g.textSpaced("MISPLACED", cMis, head.cy(), FontId::Bold, 11, 0.8f, col::warn.alpha(0.8f), Align::Center);
        g.textSpaced("ABSENT", cAbs, head.cy(), FontId::Bold, 11, 0.8f, col::textDim, Align::Center);
    }
    const Rect rows{view.x, view.y + 30, view.w, view.h - 30};
    const float contentH = static_cast<float>(hist.size()) * kRowH;
    const float scroll = updateScroll(ui, rows, rows.h, contentH);
    const float rowW = rows.w - (contentH > rows.h ? 12.f : 0.f);
    const float tileArea = (cCor - colW * 0.5f) - (view.x + 62.f) - 10.f;
    const float tw = tileWidthFor(tileArea, n, 42.f, 6.f);
    const float th = std::clamp(tw * 1.2f, 30.f, 44.f);

    ui.pushClip(rows);
    for (std::size_t i = 0; i < hist.size(); ++i) {
        const float y = rows.y + static_cast<float>(i) * kRowH - scroll;
        if (y + kRowH < rows.y || y > rows.bottom()) continue;
        const GuessRecord& rec = hist[i];
        const double born = i < rowBorn_.size() ? rowBorn_[i] : -10.0;
        const double age = ui.time - born;
        const float slide = app_.options.animations && age < 0.35 ? (1.f - easeOutCubic(static_cast<float>(age / 0.35))) * 40.f : 0.f;
        const Rect row{rows.x + slide, y + 3, rowW, kRowH - 6};
        g.fillRRect(row, 12.f, (i % 2 ? col::panel2.alpha(0.55f) : col::panel2.alpha(0.28f)));
        if (age < 1.8 && app_.options.animations)
            g.strokeRRect(row, 12.f, 1.5f, col::accent.alpha(0.6f * (1.f - static_cast<float>(age / 1.8))));
        g.text(std::to_string(rec.number), row.x + 28, row.cy(), FontId::Mono, 18, col::textDim, Align::Center);
        for (int d = 0; d < n; ++d) {
            const TileVisual v = visualFor(ui, rec, born, d);
            TileOptions o;
            o.digit = rec.guess[static_cast<std::size_t>(d)];
            o.kind = v.kind;
            o.scaleY = v.scaleY;
            o.markerAlpha = v.marker;
            drawTile(ui, {row.x + 62 + static_cast<float>(d) * (tw + 6), row.cy() - th * 0.5f, tw, th}, o);
        }
        const bool counts = !app_.options.animations || age > 0.09 * n + 0.4;
        auto num = [&](float cx, int v, Color c, bool show) {
            const std::string s = !show ? "\xC2\xB7" : (counts ? std::to_string(v) : "\xC2\xB7");
            g.text(s, cx + slide, row.cy(), FontId::Mono, 24, (show && v > 0) ? c : col::textFaint, Align::Center);
        };
        num(cCor, rec.eval.correct, col::good, true);
        num(cMis, rec.eval.misplaced, col::warn, mode != FeedbackMode::Minimal);
        num(cAbs, rec.eval.absent, col::textDim, mode != FeedbackMode::Minimal);
        if (mode == FeedbackMode::Minimal) { /* only the correct count is revealed */ }
    }
    ui.popClip();
    drawScrollbar(ui, rows, contentH);
}

void GameScreen::drawCards(Ui& ui, Rect view) {
    Gfx& g = ui.gfx;
    const auto& hist = game().history();
    const int n = game().rules().digits;
    const FeedbackMode mode = game().rules().feedback;
    const float minCard = std::max(196.f, static_cast<float>(n) * 32.f + static_cast<float>(n - 1) * 5.f + 36.f);
    const int cols = std::max(1, static_cast<int>((view.w - 14.f + kCardGap) / (minCard + kCardGap)));
    const float cardW = (view.w - 14.f - static_cast<float>(cols - 1) * kCardGap) / static_cast<float>(cols);
    const int rowsN = (static_cast<int>(hist.size()) + cols - 1) / cols;
    const float contentH = static_cast<float>(rowsN) * (kCardH + kCardGap);
    const float scroll = updateScroll(ui, view, view.h, contentH);
    const float tw = tileWidthFor(cardW - 36.f, n, 46.f, 5.f);
    const float th = std::clamp(tw * 1.2f, 30.f, 54.f);

    ui.pushClip(view);
    for (std::size_t i = 0; i < hist.size(); ++i) {
        const int r = static_cast<int>(i) / cols, c = static_cast<int>(i) % cols;
        const float y = view.y + static_cast<float>(r) * (kCardH + kCardGap) - scroll;
        if (y + kCardH < view.y || y > view.bottom()) continue;
        const GuessRecord& rec = hist[i];
        const double born = i < rowBorn_.size() ? rowBorn_[i] : -10.0;
        const double age = ui.time - born;
        const float pop = app_.options.animations && age < 0.35 ? 0.92f + 0.08f * easeOutBack(static_cast<float>(age / 0.35)) : 1.f;
        Rect card{view.x + static_cast<float>(c) * (cardW + kCardGap), y, cardW, kCardH};
        card = card.scaled(pop, pop);
        const bool fresh = age < 2.0 && app_.options.animations;
        const bool solved = rec.eval.correct == n;
        if (fresh) g.glow(card, 16.f, 18.f, col::accent.alpha(0.18f * (1.f - static_cast<float>(age / 2.0))));
        g.fillRRect(card, 16.f, col::panel2.alpha(0.8f));
        g.strokeRRect(card, 16.f, 1.4f, solved ? col::good.alpha(0.8f) : col::border);
        g.textSpaced("GUESS " + std::to_string(rec.number), card.x + 18, card.y + 20, FontId::Bold, 11, 1.4f, col::textFaint);
        const float rowTotal = tw * static_cast<float>(n) + 5.f * static_cast<float>(n - 1);
        const float sx = card.cx() - rowTotal * 0.5f;
        for (int d = 0; d < n; ++d) {
            const TileVisual v = visualFor(ui, rec, born, d);
            TileOptions o;
            o.digit = rec.guess[static_cast<std::size_t>(d)];
            o.kind = v.kind;
            o.scaleY = v.scaleY;
            o.markerAlpha = v.marker;
            drawTile(ui, {sx + static_cast<float>(d) * (tw + 5.f), card.y + 36, tw, th}, o);
        }
        const bool show = !app_.options.animations || age > 0.09 * n + 0.4;
        const float cy = card.bottom() - 34.f;
        float cx = card.x + 18.f;
        if (!show) {
            g.text("checking\xE2\x80\xA6", cx, cy + 14, FontId::Regular, 14, col::textFaint);
        } else if (mode == FeedbackMode::Minimal) {
            drawStatChip(g, cx, cy, DigitStatus::Correct, std::to_string(rec.eval.correct) + " correct", 26.f);
        } else {
            cx += drawStatChip(g, cx, cy, DigitStatus::Correct, std::to_string(rec.eval.correct), 26.f) + 6.f;
            cx += drawStatChip(g, cx, cy, DigitStatus::Misplaced, std::to_string(rec.eval.misplaced), 26.f) + 6.f;
            drawStatChip(g, cx, cy, DigitStatus::Absent, std::to_string(rec.eval.absent), 26.f);
        }
    }
    ui.popClip();
    drawScrollbar(ui, view, contentH);
}

// --- Pause overlay ----------------------------------------------------------

void GameScreen::drawPause(Ui& ui) {
    Gfx& g = ui.gfx;
    g.fillRect(g.canvas(), Color(2, 4, 10, 190));
    const Rect card{g.width() * 0.5f - 220.f, g.height() * 0.5f - 210.f, 440.f, 420.f};
    ui.panel(card, 24.f, col::panelSolid);
    g.text("Paused", card.cx(), card.y + 56, FontId::Bold, 34, col::text, Align::Center);
    g.text("The clock is stopped.", card.cx(), card.y + 92, FontId::Regular, 16, col::textDim, Align::Center);
    const float bx = card.x + 36, bw = card.w - 72;
    bool resume = ui.key(SDLK_ESCAPE) | ui.key(SDLK_RETURN);
    if (ui.button("pause.resume", {bx, card.y + 130, bw, 54}, "Resume", ButtonStyle::Primary, true, 20)) resume = true;
    if (ui.button("pause.restart", {bx, card.y + 200, bw, 50}, "Restart with a new code", ButtonStyle::Secondary)) {
        paused_ = false;
        app_.startGame();
        return;
    }
    if (ui.button("pause.menu", {bx, card.y + 266, bw, 50}, "Abandon game and leave", ButtonStyle::Danger)) {
        paused_ = false;
        app_.goTo(ScreenId::Menu);
        return;
    }
    g.text("Abandoned games are not counted in your statistics.", card.cx(), card.bottom() - 40, FontId::Regular, 13,
           col::textFaint, Align::Center);
    if (resume) { paused_ = false; app_.play(Sfx::Click); }
}

}  // namespace bc::ui
