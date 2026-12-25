#pragma once
// Composite drawing helpers shared by several screens (digit tiles, status markers, chips).
#include <string>

#include "../core/Code.h"
#include "Ui.h"

namespace bc::ui {

enum class TileKind { Empty, Entry, Neutral, Correct, Misplaced, Absent, SecretWin, SecretLoss };

struct TileOptions {
    int digit = -1;           ///< -1 draws no digit (empty slot).
    TileKind kind = TileKind::Neutral;
    bool active = false;      ///< Currently selected input slot (neon outline + caret).
    float scaleX = 1.f;       ///< Used for pop animations.
    float scaleY = 1.f;       ///< Used for flip animations.
    float markerAlpha = 1.f;  ///< Fade of the colour-blind marker glyph.
    bool caret = false;
    bool showMarker = true;
};

void drawTile(Ui& ui, Rect r, const TileOptions& o);
/// Small shape that encodes a status without relying on colour alone.
void drawMarker(Gfx& g, float cx, float cy, float size, DigitStatus s, Color c);
Color statusColor(DigitStatus s);
TileKind tileKindFor(DigitStatus s);
/// A small rounded label with a coloured marker and text, returns its width.
float drawStatChip(Gfx& g, float x, float y, DigitStatus s, const std::string& text, float height = 28.f);
void drawSectionLabel(Gfx& g, const std::string& text, float x, float y, Color c = col::textFaint);
/// Greedy word wrap into lines no wider than @p maxWidth.
std::vector<std::string> wrapText(Gfx& g, const std::string& text, FontId f, float size, float maxWidth);

}  // namespace bc::ui
