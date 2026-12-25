#pragma once
// Colour palette and shared geometry primitives for the UI layer.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace bc::ui {

struct Color {
    std::uint8_t r = 255, g = 255, b = 255, a = 255;
    constexpr Color() = default;
    constexpr Color(std::uint8_t r_, std::uint8_t g_, std::uint8_t b_, std::uint8_t a_ = 255)
        : r(r_), g(g_), b(b_), a(a_) {}
    /// Same colour with alpha replaced by @p alpha (0..1).
    constexpr Color alpha(float alpha) const {
        return Color(r, g, b, static_cast<std::uint8_t>(alpha < 0 ? 0 : (alpha > 1 ? 255 : alpha * 255.f + 0.5f)));
    }
    /// Multiply existing alpha.
    constexpr Color fade(float f) const { return alpha(f * (static_cast<float>(a) / 255.f)); }
};

inline Color mix(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    auto m = [t](std::uint8_t x, std::uint8_t y) {
        return static_cast<std::uint8_t>(static_cast<float>(x) + (static_cast<float>(y) - static_cast<float>(x)) * t + 0.5f);
    };
    return Color(m(a.r, b.r), m(a.g, b.g), m(a.b, b.b), m(a.a, b.a));
}

struct Vec2 { float x = 0, y = 0; };

struct Rect {
    float x = 0, y = 0, w = 0, h = 0;
    bool contains(float px, float py) const { return px >= x && py >= y && px < x + w && py < y + h; }
    Rect inset(float d) const { return {x + d, y + d, std::max(0.f, w - 2 * d), std::max(0.f, h - 2 * d)}; }
    Rect inset(float dx, float dy) const { return {x + dx, y + dy, std::max(0.f, w - 2 * dx), std::max(0.f, h - 2 * dy)}; }
    Rect grow(float d) const { return inset(-d); }
    Rect offset(float dx, float dy) const { return {x + dx, y + dy, w, h}; }
    float cx() const { return x + w * 0.5f; }
    float cy() const { return y + h * 0.5f; }
    float right() const { return x + w; }
    float bottom() const { return y + h; }
    /// Scale around the centre.
    Rect scaled(float sx, float sy) const {
        return {cx() - w * sx * 0.5f, cy() - h * sy * 0.5f, w * sx, h * sy};
    }
    bool intersects(const Rect& o) const { return x < o.right() && o.x < right() && y < o.bottom() && o.y < bottom(); }
};

namespace col {
inline constexpr Color bg0{6, 9, 17};
inline constexpr Color bg1{11, 16, 28};
inline constexpr Color panel{16, 23, 38, 232};
inline constexpr Color panelSolid{16, 23, 38};
inline constexpr Color panel2{24, 33, 54};
inline constexpr Color panel3{33, 45, 72};
inline constexpr Color border{43, 56, 86};
inline constexpr Color text{232, 238, 252};
inline constexpr Color textDim{140, 154, 184};
inline constexpr Color textFaint{86, 99, 130};
inline constexpr Color accent{56, 225, 255};     // neon cyan
inline constexpr Color accent2{150, 112, 255};   // violet
inline constexpr Color good{52, 245, 165};       // correct place
inline constexpr Color warn{255, 181, 71};       // wrong place
inline constexpr Color bad{255, 77, 109};        // errors / loss
inline constexpr Color absent{56, 66, 94};       // digit not in code
inline constexpr Color onAccent{4, 18, 28};
}  // namespace col

// --- Easing -----------------------------------------------------------------
inline float easeOutCubic(float t) { t = std::clamp(t, 0.f, 1.f); float u = 1 - t; return 1 - u * u * u; }
inline float easeInOut(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
inline float easeOutBack(float t) {
    t = std::clamp(t, 0.f, 1.f);
    const float c1 = 1.70158f, c3 = c1 + 1;
    float u = t - 1;
    return 1 + c3 * u * u * u + c1 * u * u;
}

}  // namespace bc::ui
