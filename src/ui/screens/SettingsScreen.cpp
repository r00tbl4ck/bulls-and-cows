#include "SettingsScreen.h"

#include <algorithm>
#include <cmath>

#include "../../App.h"
#include "../Widgets.h"

namespace bc::ui {

namespace {
constexpr float kRowH = 54.f;
constexpr float kPanelHead = 48.f;
constexpr float kPanelPad = 10.f;
constexpr float kPanelGap = 16.f;
constexpr float kCtrlH = 38.f;
constexpr int kTimeSteps[] = {0, 60, 120, 180, 300, 420, 600, 900, 1200, 1800};
constexpr int kTimeCount = static_cast<int>(sizeof(kTimeSteps) / sizeof(kTimeSteps[0]));

int timeIndex(int seconds) {
    int best = 0;
    for (int i = 0; i < kTimeCount; ++i)
        if (std::abs(kTimeSteps[i] - seconds) < std::abs(kTimeSteps[best] - seconds)) best = i;
    return best;
}
}  // namespace

void SettingsScreen::enter() {
    app_.setMood(0.f);
    scroll_ = scrollTarget_ = 0.f;
    app_.ui().setFocus("set.start");
}

void SettingsScreen::frame(Ui& ui, float) {
    Gfx& g = ui.gfx;
    GameSettings& gs = app_.settings;
    AppOptions& op = app_.options;
    const float W = g.width(), H = g.height();
    const float cw = std::min(W - 64.f, 1380.f);
    const float x0 = (W - cw) * 0.5f, x1 = x0 + cw;

    if (ui.key(SDLK_ESCAPE)) app_.goTo(ScreenId::Menu);

    // Header.
    if (ui.button("set.back", {x0, 22, 120, 44}, "Back", ButtonStyle::Secondary)) app_.goTo(ScreenId::Menu);
    g.text("Settings", x0 + 144, 34, FontId::Bold, 34, col::text);
    g.text(gs.summary(), x0 + 146, 68, FontId::Regular, 14, col::textDim);
    if (ui.button("set.start", {x1 - 200, 20, 200, 48}, "Start game", ButtonStyle::Primary, true, 18)) app_.startGame();
    if (ui.button("set.reset", {x1 - 200 - 12 - 150, 20, 150, 48}, "Reset", ButtonStyle::Ghost, true, 16)) {
        gs = GameSettings{};
        op = AppOptions{};
    }

    // Presets.
    g.textSpaced("QUICK PRESETS", x0, 100, FontId::Bold, 12, 1.8f, col::textFaint);
    struct P { Preset p; const char* name; };
    const P presets[] = {{Preset::Easy, "Easy"}, {Preset::Classic, "Classic"}, {Preset::Hard, "Hard"}, {Preset::Expert, "Expert"}};
    const float pw = (cw - 150.f - 3 * 12.f) / 4.f;
    for (int i = 0; i < 4; ++i) {
        const bool cur = gs == presetSettings(presets[i].p);
        const std::string id = std::string("set.preset.") + presets[i].name;
        if (ui.button(id.c_str(), {x0 + 150.f + static_cast<float>(i) * (pw + 12), 84, pw, 44}, presets[i].name,
                      cur ? ButtonStyle::Primary : ButtonStyle::Secondary, true, 17))
            gs = presetSettings(presets[i].p);
    }

    // Scrollable body.
    const Rect view{0, 146, W, H - 146};
    const float maxScroll = std::max(0.f, contentH_ - view.h + 16.f);
    scrollTarget_ = std::clamp(scrollTarget_ - ui.wheelIn(view) * 60.f, 0.f, maxScroll);
    scroll_ = std::clamp(ui.approach(scroll_, scrollTarget_, 14.f), 0.f, maxScroll);
    if (std::fabs(scroll_ - scrollTarget_) < 0.3f) scroll_ = scrollTarget_;

    const float colW = (cw - 24.f) / 2.f;
    float ly = view.y - scroll_, ry = ly;
    const float lx = x0, rx = x0 + colW + 24.f;

    ui.pushClip(view);
    auto beginPanel = [&](float x, float& y, const char* title, int rows) {
        const Rect p{x, y, colW, kPanelHead + static_cast<float>(rows) * kRowH + kPanelPad};
        ui.panel(p, 18.f, col::panel, col::border, false);
        g.textSpaced(title, p.x + 22, p.y + 26, FontId::Bold, 12, 1.8f, col::accent);
        y += p.h + kPanelGap;
        return p;
    };
    auto rowAt = [&](const Rect& p, int i) { return Rect{p.x + 22, p.y + kPanelHead + static_cast<float>(i) * kRowH, p.w - 44, kRowH}; };
    auto label = [&](const Rect& row, const std::string& l, const std::string& d, bool enabled = true) {
        g.text(l, row.x, row.y + 18, FontId::Bold, 16, enabled ? col::text : col::textFaint);
        if (!d.empty()) g.text(d, row.x, row.y + 38, FontId::Regular, 13, col::textDim.fade(enabled ? 1.f : 0.6f));
        g.fillRect({row.x, row.bottom() - 1, row.w, 1}, col::border.alpha(0.5f));
    };
    auto ctrl = [&](const Rect& row, float w) { return Rect{row.right() - w, row.y + (kRowH - kCtrlH) * 0.5f, w, kCtrlH}; };

    // ---- Left column: Code, Attempts ----
    {
        const Rect p = beginPanel(lx, ly, "THE CODE", 4);
        Rect r = rowAt(p, 0);
        label(r, "Code length", "How many digits the secret has");
        ui.stepper("set.digits", ctrl(r, 220), gs.digits, GameSettings::kMinDigits, GameSettings::kMaxDigits,
                   std::to_string(gs.digits) + " digits");
        r = rowAt(p, 1);
        label(r, "Repeated digits", "Allow the same digit more than once in the code");
        ui.toggle("set.repeats", ctrl(r, 60).inset(0, 0).offset(0, 0), gs.allowRepeats);
        r = rowAt(p, 2);
        label(r, "Strict guesses", gs.allowRepeats ? "Only applies when repeated digits are off" : "Guesses may not repeat digits either",
              !gs.allowRepeats);
        ui.toggle("set.strict", ctrl(r, 60), gs.strictGuesses, !gs.allowRepeats);
        r = rowAt(p, 3);
        label(r, "Allow repeat guesses", "Let you submit a code you already tried");
        ui.toggle("set.dupguess", ctrl(r, 60), gs.allowDuplicateGuesses);
    }
    {
        const Rect p = beginPanel(lx, ly, "ATTEMPTS & TIME", 3);
        Rect r = rowAt(p, 0);
        label(r, "Unlimited attempts", "Keep guessing for as long as you like");
        ui.toggle("set.unlimited", ctrl(r, 60), gs.unlimitedAttempts);
        r = rowAt(p, 1);
        label(r, "Maximum attempts", gs.unlimitedAttempts ? "Disabled while attempts are unlimited" : "Guesses allowed before you lose",
              !gs.unlimitedAttempts);
        ui.stepper("set.attempts", ctrl(r, 220), gs.maxAttempts, GameSettings::kMinAttempts, GameSettings::kMaxAttempts,
                   std::to_string(gs.maxAttempts) + (gs.maxAttempts == 1 ? " try" : " tries"), !gs.unlimitedAttempts);
        r = rowAt(p, 2);
        label(r, "Time limit", "Optional countdown for the whole game");
        int ti = timeIndex(gs.timeLimitSeconds);
        if (ui.stepper("set.time", ctrl(r, 220), ti, 0, kTimeCount - 1,
                       kTimeSteps[ti] == 0 ? "Off" : formatDuration(kTimeSteps[ti])))
            gs.timeLimitSeconds = kTimeSteps[ti];
    }

    // ---- Right column: Feedback & hints, Experience ----
    {
        const Rect p = beginPanel(rx, ry, "FEEDBACK & HINTS", 4);
        Rect r = rowAt(p, 0);
        label(r, "Feedback level", "How much each guess tells you");
        int fm = static_cast<int>(gs.feedback);
        if (ui.segmented("set.feedback", ctrl(r, 330), {"Full", "Counts", "Minimal"}, fm)) gs.feedback = static_cast<FeedbackMode>(fm);
        r = rowAt(p, 1);
        {
            const auto lines = wrapText(g, feedbackDescription(gs.feedback), FontId::Regular, 14, r.w);
            float ty = r.y + 18;
            for (const auto& l : lines) { g.text(l, r.x, ty, FontId::Regular, 14, col::accent.alpha(0.85f)); ty += 18; }
            g.fillRect({r.x, r.bottom() - 1, r.w, 1}, col::border.alpha(0.5f));
        }
        r = rowAt(p, 2);
        label(r, "Hints", "Offer a hint button during games");
        ui.toggle("set.hints", ctrl(r, 60), op.hints);
        r = rowAt(p, 3);
        label(r, "Hints per game", op.hints ? "Facts about the code you can reveal" : "Turn hints on to use this", op.hints);
        ui.stepper("set.hintcount", ctrl(r, 220), gs.hintsPerGame, 0, GameSettings::kMaxHints,
                   std::to_string(gs.hintsPerGame) + (gs.hintsPerGame == 1 ? " hint" : " hints"), op.hints);
    }
    {
        const Rect p = beginPanel(rx, ry, "EXPERIENCE", 5);
        const bool audio = app_.audio().available();
        Rect r = rowAt(p, 0);
        label(r, "Sound effects", audio ? "Key clicks, reveals and jingles" : "No audio device available", audio);
        ui.toggle("set.sound", ctrl(r, 60), op.sound, audio);
        r = rowAt(p, 1);
        label(r, "Volume", std::to_string(op.volumePercent) + "%", audio && op.sound);
        if (ui.slider("set.volume", ctrl(r, 260), op.volumePercent, 0, 100, audio && op.sound)) {
            // Audible feedback while dragging is handled by the next click; play once on release below.
        }
        if (ui.in.released && audio && op.sound && ui.hit(ctrl(r, 260).inset(0, -10))) app_.play(Sfx::Click);
        r = rowAt(p, 2);
        label(r, "Animations", "Transitions, tile flips and particles");
        ui.toggle("set.anim", ctrl(r, 60), op.animations);
        r = rowAt(p, 3);
        label(r, "History view", "Which view the game opens with");
        int hv = op.cardsView ? 1 : 0;
        if (ui.segmented("set.view", ctrl(r, 220), {"Table", "Cards"}, hv)) op.cardsView = hv == 1;
        r = rowAt(p, 4);
        label(r, "Fullscreen", "Also available with F11");
        bool fs = app_.fullscreen();
        if (ui.toggle("set.fs", ctrl(r, 60), fs)) app_.toggleFullscreen();
    }
    ui.popClip();

    contentH_ = std::max(ly, ry) - (view.y - scroll_);
    // Keep the keyboard-focused control visible.
    if (ui.keyboardNav() && ui.hasFocusRect()) {
        const Rect f = ui.focusRect();
        if (f.y < view.y + 8) scrollTarget_ = std::max(0.f, scrollTarget_ - (view.y + 8 - f.y));
        else if (f.bottom() > view.bottom() - 8) scrollTarget_ = std::min(maxScroll, scrollTarget_ + (f.bottom() - view.bottom() + 8));
    }
    if (maxScroll > 0) {
        const float trackH = view.h - 16.f, thumbH = std::max(40.f, trackH * view.h / (contentH_ + 16.f));
        const float t = scroll_ / maxScroll;
        g.fillRRect({W - 12.f, view.y + 8 + (trackH - thumbH) * t, 4.f, thumbH}, 2.f, col::textFaint.alpha(0.7f));
    }
    gs.normalize();
}

}  // namespace bc::ui
