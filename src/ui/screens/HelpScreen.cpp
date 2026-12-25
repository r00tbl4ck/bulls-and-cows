#include "HelpScreen.h"

#include "../../App.h"
#include "../Widgets.h"

namespace bc::ui {

void HelpScreen::enter() {
    app_.setMood(0.f);
    app_.ui().setFocus("help.back");
}

void HelpScreen::frame(Ui& ui, float) {
    Gfx& g = ui.gfx;
    const float W = g.width(), H = g.height();
    const float cw = std::min(W - 64.f, 1280.f);
    const float x0 = (W - cw) * 0.5f;
    if (ui.key(SDLK_ESCAPE)) app_.goTo(ScreenId::Menu);
    if (ui.button("help.back", {x0, 22, 120, 44}, "Back", ButtonStyle::Secondary)) app_.goTo(ScreenId::Menu);
    g.text("How to Play", x0 + 144, 34, FontId::Bold, 34, col::text);
    g.text("Bulls & Cows is a code-breaking game: find the hidden number using the clues.", x0 + 146, 68, FontId::Regular, 14, col::textDim);

    const float colW = (cw - 24.f) / 2.f;
    const float top = 100.f;
    auto para = [&](float x, float y, float w, const std::string& s, Color c = col::text) {
        for (const auto& l : wrapText(g, s, FontId::Regular, 16, w)) { g.text(l, x, y, FontId::Regular, 16, c); y += 24; }
        return y;
    };

    // Left: goal + feedback.
    {
        const Rect p{x0, top, colW, 232};
        ui.panel(p, 18.f, col::panel, col::border, false);
        drawSectionLabel(g, "THE GOAL", p.x + 24, p.y + 28, col::accent);
        float y = para(p.x + 24, p.y + 62, p.w - 48,
                       "The computer picks a secret code made of digits 0-9. Type a guess of the same length and "
                       "press Enter. After every guess you get clues. Use them to deduce the code before you run out "
                       "of attempts (or time).");
        para(p.x + 24, y + 6, p.w - 48, "Pick the length, repeats, attempts and how much feedback you get in Settings.", col::textDim);
    }
    {
        const Rect p{x0, top + 248.f, colW, std::max(300.f, H - 24.f - (top + 248.f))};
        ui.panel(p, 18.f, col::panel, col::border, false);
        drawSectionLabel(g, "READING THE CLUES", p.x + 24, p.y + 28, col::accent);
        // Worked example computed with the real evaluator so it can never be wrong.
        const Code secret{4, 8, 2, 1}, guess{4, 1, 9, 5};
        const Evaluation ev = evaluate(secret, guess);
        g.text("If the secret is", p.x + 24, p.y + 66, FontId::Regular, 15, col::textDim);
        for (int i = 0; i < 4; ++i) {
            TileOptions o;
            o.kind = TileKind::Neutral;
            o.digit = 0;
            o.digit = secret[static_cast<std::size_t>(i)];
            o.showMarker = false;
            drawTile(ui, {p.x + 170 + static_cast<float>(i) * 50, p.y + 46, 42, 42}, o);
        }
        g.text("and you guess", p.x + 24, p.y + 116, FontId::Regular, 15, col::textDim);
        for (int i = 0; i < 4; ++i) {
            TileOptions o;
            o.kind = tileKindFor(ev.perDigit[static_cast<std::size_t>(i)]);
            o.digit = guess[static_cast<std::size_t>(i)];
            drawTile(ui, {p.x + 170 + static_cast<float>(i) * 50, p.y + 96, 42, 42}, o);
        }
        float y = p.y + 166;
        const struct { DigitStatus s; const char* t; } legend[] = {
            {DigitStatus::Correct, "Right digit in the right place - the 4 (a \"bull\")."},
            {DigitStatus::Misplaced, "The digit is in the code but somewhere else - the 1 (a \"cow\")."},
            {DigitStatus::Absent, "The digit is not in the code (any more) - the 9 and the 5."}};
        for (const auto& it : legend) {
            drawMarker(g, p.x + 32, y + 6, 12.f, it.s, statusColor(it.s));
            y = para(p.x + 52, y - 4, p.w - 76, it.t) + 8;
        }
    }

    // Right: feedback levels + controls.
    {
        const Rect p{x0 + colW + 24.f, top, colW, 232};
        ui.panel(p, 18.f, col::panel, col::border, false);
        drawSectionLabel(g, "FEEDBACK LEVELS", p.x + 24, p.y + 28, col::accent);
        float y = p.y + 62;
        const FeedbackMode ms[] = {FeedbackMode::Full, FeedbackMode::Counts, FeedbackMode::Minimal};
        for (auto m : ms) {
            g.text(feedbackName(m), p.x + 24, y, FontId::Bold, 16, col::text);
            y += 24;
            y = para(p.x + 24, y, p.w - 48, feedbackDescription(m), col::textDim) + 8;
        }
    }
    {
        const Rect p{x0 + colW + 24.f, top + 248.f, colW, std::max(300.f, H - 24.f - (top + 248.f))};
        ui.panel(p, 18.f, col::panel, col::border, false);
        drawSectionLabel(g, "CONTROLS", p.x + 24, p.y + 28, col::accent);
        const struct { const char* k; const char* d; } keys[] = {
            {"0-9", "Enter a digit (keypad works too)"}, {"Backspace", "Delete the previous digit"},
            {"Left / Right", "Move between digit slots"},  {"Enter", "Submit your guess"},
            {"H", "Reveal a hint (if enabled)"},          {"Tab", "Switch table / card history"},
            {"Esc", "Pause or go back"},                  {"F11 / Alt+Enter", "Toggle fullscreen"},
            {"Mouse wheel", "Scroll the guess history"}};
        float y = p.y + 66;
        for (const auto& k : keys) {
            const float kw = g.measure(k.k, FontId::Mono, 14).x + 22;
            g.fillRRect({p.x + 24, y - 14, kw, 28}, 8.f, col::panel3);
            g.strokeRRect({p.x + 24, y - 14, kw, 28}, 8.f, 1.f, col::border);
            g.text(k.k, p.x + 24 + kw * 0.5f, y, FontId::Mono, 14, col::accent, Align::Center);
            g.text(k.d, p.x + 24 + std::max(kw, 150.f) + 14, y, FontId::Regular, 15, col::textDim);
            y += 36;
        }
    }
}

}  // namespace bc::ui
