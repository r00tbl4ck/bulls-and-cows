#include "MenuScreen.h"

#include <cmath>

#include "../../App.h"
#include "../Widgets.h"

namespace bc::ui {

void MenuScreen::enter() {
    app_.setMood(0.f);
    app_.ui().setFocus("menu.new");
}

void MenuScreen::frame(Ui& ui, float) {
    Gfx& g = ui.gfx;
    const float W = g.width(), H = g.height();
    const float cx = W * 0.5f;
    const float top = std::max(0.f, (H - 800.f) * 0.5f);

    // Title block with a soft neon halo.
    g.radialGlow(cx, top + 150, 420.f, col::accent.alpha(0.10f));
    g.textSpaced("BULLS & COWS", cx, top + 120, FontId::Bold, 66, 8.f, col::text, Align::Center);
    g.text("Crack the secret code before it cracks you.", cx, top + 178, FontId::Regular, 20, col::textDim, Align::Center);

    // A "lock" of tiles that scrambles and settles - purely decorative.
    const int n = app_.settings.digits;
    const float tw = std::min(58.f, 420.f / static_cast<float>(n)), gap = 10.f;
    const float th = tw * 1.2f;
    const float sx = cx - (tw * static_cast<float>(n) + gap * static_cast<float>(n - 1)) * 0.5f;
    const double cycle = std::fmod(ui.time, 6.5);
    for (int i = 0; i < n; ++i) {
        const double lockAt = 0.9 + 0.35 * i;
        const bool locked = cycle > lockAt;
        TileOptions o;
        o.showMarker = false;
        std::string s = "?";
        if (app_.options.animations) {
            if (!locked) {
                o.kind = TileKind::Neutral;
                s = std::to_string((static_cast<int>(ui.time * 14.0) * 7 + i * 3) % 10);
            } else {
                o.kind = TileKind::Entry;
            }
        } else {
            o.kind = TileKind::Entry;
        }
        const Rect r{sx + static_cast<float>(i) * (tw + gap), top + 214, tw, th};
        drawTile(ui, r, o);
        const bool scrambling = app_.options.animations && !locked;
        g.text(s, r.cx(), r.cy() + 2, FontId::Mono, th * 0.55f, scrambling ? col::textDim : col::accent, Align::Center);
    }

    // Buttons.
    const float bw = 380.f, bx = cx - bw * 0.5f;
    float y = top + 214 + th + 44;
    if (ui.button("menu.new", {bx, y, bw, 58}, "New Game", ButtonStyle::Primary, true, 22)) app_.startGame();
    y += 72;
    g.text(app_.settings.summary(), cx, y - 8, FontId::Regular, 13, col::textFaint, Align::Center);
    y += 14;
    if (ui.button("menu.settings", {bx, y, bw, 52}, "Settings", ButtonStyle::Secondary)) app_.goTo(ScreenId::Settings);
    y += 64;
    if (ui.button("menu.stats", {bx, y, bw, 52}, "Statistics & History", ButtonStyle::Secondary)) app_.goTo(ScreenId::Stats);
    y += 64;
    if (ui.button("menu.help", {bx, y, bw, 52}, "How to Play", ButtonStyle::Secondary)) app_.goTo(ScreenId::Help);
    y += 64;
    const float half = (bw - 12) / 2;
    if (ui.button("menu.fs", {bx, y, half, 48}, app_.fullscreen() ? "Windowed" : "Fullscreen", ButtonStyle::Ghost, true, 16))
        app_.toggleFullscreen();
    if (ui.button("menu.quit", {bx + half + 12, y, half, 48}, "Quit", ButtonStyle::Ghost, true, 16)) app_.quit();

    // Footer.
    const auto& st = app_.stats;
    std::string sess = st.games() == 0 ? "No games played yet this session"
                                       : "This session: " + std::to_string(st.wins()) + (st.wins() == 1 ? " win" : " wins") + " \xC2\xB7 " +
                                             std::to_string(st.losses()) + (st.losses() == 1 ? " loss" : " losses");
    g.text(sess, 32, H - 28, FontId::Regular, 14, col::textDim);
    g.text("F11  fullscreen     Esc  back     Tab  navigate", W - 32, H - 28, FontId::Regular, 14, col::textFaint, Align::Right);
    if (!app_.audio().available() && app_.options.sound)
        g.text("Audio device unavailable \xC2\xB7 sound disabled", cx, H - 28, FontId::Regular, 13, col::warn.alpha(0.8f), Align::Center);
}

}  // namespace bc::ui
