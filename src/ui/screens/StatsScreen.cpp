#include "StatsScreen.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../../App.h"
#include "../Widgets.h"

namespace bc::ui {

namespace {
std::string shortRules(const GameSettings& r) {
    std::string s = std::to_string(r.digits) + (r.allowRepeats ? " digits, repeats" : " digits, unique");
    s += r.unlimitedAttempts ? ", \xE2\x88\x9E tries" : ", " + std::to_string(r.maxAttempts) + " tries";
    s += r.feedback == FeedbackMode::Full ? ", full" : r.feedback == FeedbackMode::Counts ? ", counts" : ", minimal";
    return s;
}
}  // namespace

void StatsScreen::enter() {
    app_.setMood(0.f);
    scroll_ = scrollTarget_ = 0.f;
    app_.ui().setFocus("stats.back");
}

void StatsScreen::frame(Ui& ui, float) {
    Gfx& g = ui.gfx;
    const SessionStats& st = app_.stats;
    const float W = g.width(), H = g.height();
    const float cw = std::min(W - 64.f, 1380.f);
    const float x0 = (W - cw) * 0.5f, x1 = x0 + cw;
    if (ui.key(SDLK_ESCAPE)) app_.goTo(ScreenId::Menu);

    if (ui.button("stats.back", {x0, 22, 120, 44}, "Back", ButtonStyle::Secondary)) app_.goTo(ScreenId::Menu);
    g.text("Statistics & History", x0 + 144, 34, FontId::Bold, 34, col::text);
    g.text("This session only - nothing is saved when you close the game.", x0 + 146, 68, FontId::Regular, 14, col::textDim);

    // ---- Left: stat cards + distribution ----
    const float leftW = 470.f;
    const float top = 100.f;
    const float cardW = (leftW - 12.f) / 2.f, cardH = 100.f;
    auto card = [&](int i, const char* lab, const std::string& val, Color vc, const std::string& sub = "") {
        const Rect r{x0 + static_cast<float>(i % 2) * (cardW + 12), top + static_cast<float>(i / 2) * (cardH + 12), cardW, cardH};
        ui.panel(r, 16.f, col::panel, col::border, false);
        g.textSpaced(lab, r.x + 18, r.y + 22, FontId::Bold, 11, 1.4f, col::textFaint);
        g.text(val, r.x + 18, r.y + 54, FontId::Mono, g.fitSize(val, FontId::Mono, 32, cardW - 36), vc);
        if (!sub.empty()) g.text(sub, r.x + 18, r.y + 82, FontId::Regular, 12, col::textDim);
    };
    char buf[32];
    card(0, "WINS", std::to_string(st.wins()), col::good);
    card(1, "LOSSES", std::to_string(st.losses()), st.losses() ? col::bad : col::text);
    std::snprintf(buf, sizeof buf, "%d%%", static_cast<int>(std::lround(st.winRate() * 100)));
    card(2, "WIN RATE", st.games() ? buf : "-", col::accent, std::to_string(st.games()) + (st.games() == 1 ? " game played" : " games played"));
    std::snprintf(buf, sizeof buf, "%.1f", st.averageAttempts());
    card(3, "AVG ATTEMPTS", st.wins() ? buf : "-", col::text, "per win");
    card(4, "BEST RESULT", st.bestResult() ? std::to_string(st.bestResult()) : "-", col::warn,
         st.bestResult() ? (st.bestResult() == 1 ? "guess" : "guesses") : "no win yet");
    card(5, "WIN STREAK", std::to_string(st.currentStreak()), col::text, "best: " + std::to_string(st.bestStreak()));

    // Distribution chart.
    const float chartTop = top + 3 * (cardH + 12);
    const Rect chart{x0, chartTop, leftW, std::max(180.f, H - 24.f - 66.f - chartTop)};
    ui.panel(chart, 16.f, col::panel, col::border, false);
    drawSectionLabel(g, "GUESSES NEEDED PER WIN", chart.x + 18, chart.y + 24);
    if (st.wins() == 0) {
        g.text("Win a game to see your distribution.", chart.cx(), chart.cy() + 10, FontId::Regular, 15, col::textFaint, Align::Center);
    } else {
        const int buckets = std::min(10, std::max(3, st.longestWin()));
        std::vector<int> counts(static_cast<std::size_t>(buckets), 0);
        for (int b = 1; b <= st.longestWin(); ++b)
            counts[static_cast<std::size_t>(std::min(b, buckets) - 1)] += st.winsWithGuesses(b);
        const int mx = std::max(1, *std::max_element(counts.begin(), counts.end()));
        const Rect plot{chart.x + 24, chart.y + 52, chart.w - 48, chart.h - 52 - 40};
        const float bw = plot.w / static_cast<float>(buckets);
        for (int i = 0; i < buckets; ++i) {
            const float hgt = plot.h * static_cast<float>(counts[static_cast<std::size_t>(i)]) / static_cast<float>(mx);
            const Rect b{plot.x + static_cast<float>(i) * bw + bw * 0.18f, plot.bottom() - hgt, bw * 0.64f, hgt};
            g.fillRRect({b.x, plot.bottom() - 3, b.w, 3}, 1.5f, col::border);
            if (counts[static_cast<std::size_t>(i)] > 0) {
                g.glow(b, 6.f, 10.f, col::accent.alpha(0.2f));
                g.fillRRect(b, 6.f, col::accent);
                g.text(std::to_string(counts[static_cast<std::size_t>(i)]), b.cx(), b.y - 12, FontId::Mono, 15, col::text, Align::Center);
            }
            const std::string lab = (i == buckets - 1 && st.longestWin() > buckets) ? std::to_string(buckets) + "+" : std::to_string(i + 1);
            g.text(lab, b.cx(), plot.bottom() + 18, FontId::Mono, 14, col::textDim, Align::Center);
        }
    }
    if (ui.button("stats.clear", {x0, H - 24.f - 50.f, leftW, 50}, "Clear session statistics", ButtonStyle::Danger, st.games() > 0, 16))
        app_.stats.clear();

    // ---- Right: history table ----
    const Rect tbl{x0 + leftW + 24.f, top, x1 - (x0 + leftW + 24.f), H - 24.f - top};
    ui.panel(tbl, 18.f, col::panel, col::border, false);
    drawSectionLabel(g, "GAME HISTORY", tbl.x + 22, tbl.y + 28);
    const float cols[] = {tbl.x + 22, tbl.x + 76, tbl.x + 160, tbl.x + 330, tbl.x + 410, tbl.x + 478};
    const char* heads[] = {"#", "RESULT", "SECRET", "GUESSES", "TIME", "HINTS"};
    const float hy = tbl.y + 64;
    for (int i = 0; i < 6; ++i) g.textSpaced(heads[i], cols[i], hy, FontId::Bold, 11, 1.4f, col::textFaint);
    g.textSpaced("RULES", tbl.x + 548, hy, FontId::Bold, 11, 1.4f, col::textFaint);
    const Rect rows{tbl.x + 10, tbl.y + 82, tbl.w - 20, tbl.h - 96};
    const auto& hist = st.history();
    if (hist.empty()) {
        g.text("No finished games yet", rows.cx(), rows.cy() - 12, FontId::Bold, 22, col::textDim, Align::Center);
        g.text("Finish a round and it will show up here.", rows.cx(), rows.cy() + 20, FontId::Regular, 16, col::textFaint, Align::Center);
        return;
    }
    const float rowH = 46.f;
    const float contentH = static_cast<float>(hist.size()) * rowH;
    const float maxScroll = std::max(0.f, contentH - rows.h);
    scrollTarget_ = std::clamp(scrollTarget_ - ui.wheelIn(rows) * 56.f, 0.f, maxScroll);
    scroll_ = std::clamp(ui.approach(scroll_, scrollTarget_, 14.f), 0.f, maxScroll);
    ui.pushClip(rows);
    for (std::size_t k = 0; k < hist.size(); ++k) {
        const GameSummary& h = hist[hist.size() - 1 - k];  // newest first
        const float y = rows.y + static_cast<float>(k) * rowH - scroll_;
        if (y + rowH < rows.y || y > rows.bottom()) continue;
        const Rect r{rows.x, y + 2, rows.w - (maxScroll > 0 ? 10.f : 0.f), rowH - 4};
        g.fillRRect(r, 10.f, k % 2 ? col::panel2.alpha(0.5f) : col::panel2.alpha(0.25f));
        const float cy = r.cy();
        g.text(std::to_string(h.index), cols[0] + 10 - 22 + 22, cy, FontId::Mono, 16, col::textDim);
        g.fillRRect({cols[1] - 2, cy - 11, 62, 22}, 11.f, (h.won ? col::good : col::bad).alpha(0.16f));
        g.text(h.won ? "WIN" : "LOSS", cols[1] + 29, cy, FontId::Bold, 12, h.won ? col::good : col::bad, Align::Center);
        g.text(toString(h.secret), cols[2], cy, FontId::Mono, 18, col::text);
        const std::string guesses = h.rules.unlimitedAttempts ? std::to_string(h.guesses) : std::to_string(h.guesses) + " / " + std::to_string(h.rules.maxAttempts);
        g.text(guesses, cols[3], cy, FontId::Mono, 16, col::text);
        g.text(formatDuration(h.seconds), cols[4], cy, FontId::Mono, 16, col::textDim);
        g.text(std::to_string(h.hintsUsed), cols[5], cy, FontId::Mono, 16, col::textDim);
        const float rx = tbl.x + 548;
        g.text(shortRules(h.rules), rx, cy, FontId::Regular, g.fitSize(shortRules(h.rules), FontId::Regular, 14, r.right() - rx - 8), col::textDim);
    }
    ui.popClip();
    if (maxScroll > 0) {
        const float thumbH = std::max(36.f, rows.h * rows.h / contentH);
        g.fillRRect({rows.right() - 6, rows.y + (rows.h - thumbH) * (scroll_ / maxScroll), 4, thumbH}, 2.f, col::textFaint.alpha(0.7f));
    }
}

}  // namespace bc::ui
