#include "Widgets.h"

#include <sstream>

namespace bc::ui {

Color statusColor(DigitStatus s) {
    switch (s) {
    case DigitStatus::Correct: return col::good;
    case DigitStatus::Misplaced: return col::warn;
    case DigitStatus::Absent: return col::textFaint;
    }
    return col::text;
}

TileKind tileKindFor(DigitStatus s) {
    switch (s) {
    case DigitStatus::Correct: return TileKind::Correct;
    case DigitStatus::Misplaced: return TileKind::Misplaced;
    case DigitStatus::Absent: return TileKind::Absent;
    }
    return TileKind::Neutral;
}

void drawMarker(Gfx& g, float cx, float cy, float size, DigitStatus s, Color c) {
    const float r = size * 0.5f;
    switch (s) {
    case DigitStatus::Correct:  // filled dot
        g.fillRRect({cx - r, cy - r, size, size}, r, c);
        break;
    case DigitStatus::Misplaced:  // ring
        g.strokeRRect({cx - r, cy - r, size, size}, r, std::max(1.2f, size * 0.22f), c);
        break;
    case DigitStatus::Absent:  // dash
        g.fillRRect({cx - r, cy - size * 0.1f, size, size * 0.2f}, size * 0.1f, c);
        break;
    }
}

void drawTile(Ui& ui, Rect r, const TileOptions& o) {
    Gfx& g = ui.gfx;
    Color fill = col::panel, border = col::border, text = col::text, glow = Color(0, 0, 0, 0);
    switch (o.kind) {
    case TileKind::Empty: fill = Color(10, 15, 27, 220); border = col::border; break;
    case TileKind::Entry: fill = col::panel2; border = col::accent.alpha(0.55f); glow = col::accent.alpha(0.10f); break;
    case TileKind::Neutral: fill = col::panel3; border = col::border; break;
    case TileKind::Correct: fill = col::good.alpha(0.16f); border = col::good; text = col::good; glow = col::good.alpha(0.30f); break;
    case TileKind::Misplaced: fill = col::warn.alpha(0.15f); border = col::warn; text = col::warn; glow = col::warn.alpha(0.26f); break;
    case TileKind::Absent: fill = col::panel2; border = col::border; text = col::textDim; break;
    case TileKind::SecretWin: fill = col::good.alpha(0.16f); border = col::good; text = col::good; glow = col::good.alpha(0.40f); break;
    case TileKind::SecretLoss: fill = col::bad.alpha(0.14f); border = col::bad; text = Color(255, 150, 170); glow = col::bad.alpha(0.36f); break;
    }
    if (o.active) { border = col::accent; glow = col::accent.alpha(0.35f); fill = mix(fill, col::accent, 0.08f); }
    const Rect d = r.scaled(o.scaleX, o.scaleY);
    const float rad = std::min(12.f, d.h * 0.28f);
    if (glow.a > 0 && o.scaleY > 0.5f) g.glow(d, rad, o.active ? 20.f : 14.f, glow);
    g.fillRRect(d, rad, fill);
    g.strokeRRect(d, rad, o.active ? 2.f : 1.4f, border);
    if (o.digit >= 0 && o.scaleY > 0.15f) {
        const float fs = std::min(d.h * 0.62f, d.w * 0.78f);
        g.text(std::string(1, static_cast<char>('0' + o.digit)), d.cx(), d.cy() + fs * 0.04f, FontId::Mono, fs, text, Align::Center);
    }
    if (o.caret && o.digit < 0) {
        const float a = 0.35f + 0.65f * (0.5f + 0.5f * std::sin(static_cast<float>(ui.time) * 5.f));
        g.fillRRect({d.cx() - 1.5f, d.cy() - d.h * 0.22f, 3.f, d.h * 0.44f}, 1.5f, col::accent.alpha(a));
    }
    if (o.showMarker && o.markerAlpha > 0.01f && o.scaleY > 0.6f && d.w >= 24.f &&
        (o.kind == TileKind::Correct || o.kind == TileKind::Misplaced || o.kind == TileKind::Absent)) {
        const DigitStatus st = o.kind == TileKind::Correct ? DigitStatus::Correct
                              : o.kind == TileKind::Misplaced ? DigitStatus::Misplaced : DigitStatus::Absent;
        const float ms = std::clamp(d.h * 0.17f, 5.f, 9.f);
        drawMarker(g, d.right() - ms - 3.f, d.y + ms + 3.f, ms, st, statusColor(st).fade(o.markerAlpha));
    }
}

float drawStatChip(Gfx& g, float x, float y, DigitStatus s, const std::string& text, float height) {
    const float tw = g.measure(text, FontId::Bold, 15.f).x;
    const float w = tw + height + 8.f;
    const Color c = s == DigitStatus::Absent ? col::textDim : statusColor(s);
    g.fillRRect({x, y, w, height}, height * 0.5f, c.alpha(0.12f));
    g.strokeRRect({x, y, w, height}, height * 0.5f, 1.f, c.alpha(0.45f));
    drawMarker(g, x + height * 0.5f, y + height * 0.5f, height * 0.3f, s, c);
    g.text(text, x + height * 0.5f + height * 0.3f, y + height * 0.5f + 1.f, FontId::Bold, 15.f, c);
    return w;
}

void drawSectionLabel(Gfx& g, const std::string& text, float x, float y, Color c) {
    g.textSpaced(text, x, y, FontId::Bold, 12.f, 1.8f, c);
}

std::vector<std::string> wrapText(Gfx& g, const std::string& text, FontId f, float size, float maxWidth) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    std::string word, cur;
    while (in >> word) {
        const std::string trial = cur.empty() ? word : cur + " " + word;
        if (cur.empty() || g.measure(trial, f, size).x <= maxWidth) cur = trial;
        else { lines.push_back(cur); cur = word; }
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

}  // namespace bc::ui
