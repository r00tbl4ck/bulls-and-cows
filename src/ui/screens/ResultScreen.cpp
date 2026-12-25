#include "ResultScreen.h"

#include <cmath>

#include "../../App.h"
#include "../Widgets.h"

namespace bc::ui {

void ResultScreen::enter() {
    enteredAt_ = -1;
    confetti_.clear();
    if (!app_.game || !app_.game->finished()) { app_.goTo(ScreenId::Menu); return; }
    won_ = app_.game->state() == GameState::Won;
    app_.setMood(won_ ? 1.f : -1.f);
    app_.ui().setFocus("res.again");
    if (won_ && app_.options.animations) confetti_.burst(app_.gfx().width(), 140);
}

void ResultScreen::frame(Ui& ui, float dt) {
    if (!app_.game || !app_.game->finished()) return;
    Gfx& g = ui.gfx;
    const Game& gm = *app_.game;
    if (enteredAt_ < 0) enteredAt_ = ui.time;
    const double age = ui.time - enteredAt_;
    const float W = g.width(), H = g.height();
    const Color accent = won_ ? col::good : col::bad;

    if (ui.key(SDLK_ESCAPE)) app_.goTo(ScreenId::Menu);

    if (app_.options.animations) confetti_.update(dt, H);

    if (app_.options.animations) confetti_.draw(g);

    const Rect card{(W - 840.f) * 0.5f, std::max(24.f, (H - 600.f) * 0.5f), 840.f, 600.f};
    const float pop = app_.options.animations ? 0.94f + 0.06f * easeOutBack(static_cast<float>(age / 0.45)) : 1.f;
    const Rect c = card.scaled(pop, pop);
    g.glow(c, 26.f, 40.f, accent.alpha(0.16f));
    ui.panel(c, 26.f, col::panelSolid, accent.alpha(0.55f), false);
    const float cx = c.cx();

    g.textSpaced("GAME " + std::to_string(app_.stats.games()), cx, c.y + 40, FontId::Bold, 13, 3.f, col::textFaint, Align::Center);
    const std::string title = won_ ? "CODE CRACKED" : "ACCESS DENIED";
    // Glitch effect on defeat.
    if (!won_ && app_.options.animations && std::fmod(ui.time, 2.4) < 0.14) {
        g.textSpaced(title, cx - 4, c.y + 98, FontId::Bold, 52, 6.f, col::bad.alpha(0.7f), Align::Center);
        g.textSpaced(title, cx + 4, c.y + 98, FontId::Bold, 52, 6.f, col::accent.alpha(0.6f), Align::Center);
    }
    g.radialGlow(cx, c.y + 98, 260.f, accent.alpha(0.10f));
    g.textSpaced(title, cx, c.y + 98, FontId::Bold, 52, 6.f, accent, Align::Center);

    std::string sub;
    if (won_) {
        sub = "You broke the code in " + std::to_string(gm.guessCount()) + (gm.guessCount() == 1 ? " guess." : " guesses.");
        if (app_.stats.wins() > 1 && gm.guessCount() == app_.stats.bestResult()) sub += "  New session best!";
    } else {
        sub = gm.lossReason() == LossReason::OutOfTime ? "The clock ran out before you found the code."
                                                       : "You used all " + std::to_string(gm.guessCount()) + " attempts.";
    }
    g.text(sub, cx, c.y + 148, FontId::Regular, 19, col::textDim, Align::Center);

    // Secret code reveal.
    drawSectionLabel(g, "THE SECRET CODE", cx - g.measureSpaced("THE SECRET CODE", FontId::Bold, 12, 1.8f) * 0.5f, c.y + 196, accent);
    const Code secret = *gm.secret();
    const int n = static_cast<int>(secret.size());
    const float gap = n <= 6 ? 14.f : 8.f;
    const float tw = std::min(78.f, (c.w - 120.f - gap * static_cast<float>(n - 1)) / static_cast<float>(n));
    const float th = tw * 1.2f;
    const float sx = cx - (tw * static_cast<float>(n) + gap * static_cast<float>(n - 1)) * 0.5f;
    for (int i = 0; i < n; ++i) {
        const double a = age - 0.35 - 0.12 * i;
        float sy = 1.f;
        bool shown = true;
        if (app_.options.animations && a < 0.4) {
            if (a < 0) shown = false;
            else if (a < 0.2) { sy = 1.f - static_cast<float>(a / 0.2); shown = false; }
            else sy = static_cast<float>((a - 0.2) / 0.2);
        }
        TileOptions o;
        o.kind = won_ ? TileKind::SecretWin : TileKind::SecretLoss;
        o.digit = shown ? secret[static_cast<std::size_t>(i)] : -1;
        o.scaleY = std::max(0.05f, sy);
        o.showMarker = false;
        drawTile(ui, {sx + static_cast<float>(i) * (tw + gap), c.y + 218, tw, th}, o);
    }

    // Mini stats.
    const float sy0 = c.y + 218 + th + 36;
    const float cellW = (c.w - 72.f - 3 * 12.f) / 4.f;
    auto mini = [&](int i, const char* lab, const std::string& val, Color vc) {
        const Rect r{c.x + 36 + static_cast<float>(i) * (cellW + 12), sy0, cellW, 74};
        g.fillRRect(r, 14.f, col::panel2.alpha(0.8f));
        g.strokeRRect(r, 14.f, 1.f, col::border);
        g.textSpaced(lab, r.cx(), r.y + 20, FontId::Bold, 11, 1.4f, col::textFaint, Align::Center);
        g.text(val, r.cx(), r.y + 48, FontId::Mono, 26, vc, Align::Center);
    };
    const std::string guessTxt = gm.rules().unlimitedAttempts ? std::to_string(gm.guessCount())
                                                              : std::to_string(gm.guessCount()) + " / " + std::to_string(gm.rules().maxAttempts);
    mini(0, "GUESSES", guessTxt, col::text);
    mini(1, "TIME", formatDuration(static_cast<int>(gm.elapsed())), col::text);
    mini(2, "HINTS USED", std::to_string(gm.hints().size()), col::text);
    mini(3, "SESSION", std::to_string(app_.stats.wins()) + " - " + std::to_string(app_.stats.losses()), col::accent);
    g.text(gm.rules().summary(), cx, sy0 + 100, FontId::Regular, 14, col::textFaint, Align::Center);

    // Actions.
    const float by = c.bottom() - 84;
    const float bx = c.x + 36;
    const float gp = 12.f;
    const float wPlay = 240.f, wOther = (c.w - 72.f - wPlay - 3 * gp) / 3.f;
    if (ui.button("res.again", {bx, by, wPlay, 54}, "Play again", ButtonStyle::Primary, true, 20)) app_.startGame();
    if (ui.button("res.review", {bx + wPlay + gp, by, wOther, 54}, "Review board", ButtonStyle::Secondary, true, 16)) app_.reviewBoard();
    if (ui.button("res.settings", {bx + wPlay + gp + (wOther + gp), by, wOther, 54}, "Settings", ButtonStyle::Secondary, true, 16))
        app_.goTo(ScreenId::Settings);
    if (ui.button("res.menu", {bx + wPlay + gp + 2 * (wOther + gp), by, wOther, 54}, "Main menu", ButtonStyle::Secondary, true, 16))
        app_.goTo(ScreenId::Menu);

}

}  // namespace bc::ui
