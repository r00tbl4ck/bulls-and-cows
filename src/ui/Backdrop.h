#pragma once
// Animated background shared by all screens plus the win-screen confetti.
#include <vector>

#include "Gfx.h"

namespace bc::ui {

class Backdrop {
public:
    Backdrop();
    /// @param mood  -1 = defeat (red), 0 = neutral, +1 = victory (green).
    void draw(Gfx& g, double time, float dt, bool animated, float mood);

private:
    struct Glyph { float x, y, speed, size, alpha, phase; int digit; };
    std::vector<Glyph> glyphs_;
};

class Confetti {
public:
    void burst(float width, int count);
    void clear() { pieces_.clear(); }
    void update(float dt, float height);
    void draw(Gfx& g) const;
    bool active() const { return !pieces_.empty(); }

private:
    struct Piece { float x, y, vx, vy, angle, spin, w, h; Color color; };
    std::vector<Piece> pieces_;
};

}  // namespace bc::ui
