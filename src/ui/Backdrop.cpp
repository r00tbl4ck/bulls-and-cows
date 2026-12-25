#include "Backdrop.h"

#include <cmath>
#include <random>

namespace bc::ui {

namespace {
std::mt19937& rng() {
    static std::mt19937 r{std::random_device{}()};
    return r;
}
float rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng()); }
}  // namespace

Backdrop::Backdrop() {
    for (int i = 0; i < 46; ++i)
        glyphs_.push_back({rnd(0, 1), rnd(0, 1), rnd(0.006f, 0.022f), rnd(16.f, 44.f), rnd(0.035f, 0.10f),
                           rnd(0, 6.28f), static_cast<int>(rnd(0, 9.99f))});
}

void Backdrop::draw(Gfx& g, double time, float dt, bool animated, float mood) {
    const float W = g.width(), H = g.height();
    g.clear(col::bg0);
    g.gradientV(g.canvas(), col::bg1, col::bg0);

    const float t = animated ? static_cast<float>(time) : 0.f;
    // Ambient colour pools.
    Color a = mix(col::accent2, mix(col::bad, col::good, (mood + 1.f) * 0.5f), std::fabs(mood) * 0.8f);
    Color b = mix(col::accent, mix(col::bad, col::good, (mood + 1.f) * 0.5f), std::fabs(mood) * 0.8f);
    g.radialGlow(W * (0.18f + 0.04f * std::sin(t * 0.25f)), H * 0.12f, 760.f, a.alpha(0.16f));
    g.radialGlow(W * (0.86f + 0.03f * std::cos(t * 0.21f)), H * 0.92f, 820.f, b.alpha(0.12f));

    // Fine grid.
    const float step = 64.f;
    const float drift = animated ? std::fmod(t * 4.f, step) : 0.f;
    for (float x = -drift; x < W; x += step) g.fillRect({x, 0, 1.f, H}, Color(120, 150, 220, 9));
    for (float y = -drift; y < H; y += step) g.fillRect({0, y, W, 1.f}, Color(120, 150, 220, 9));

    // Drifting digits.
    for (auto& gl : glyphs_) {
        if (animated) {
            gl.y -= gl.speed * dt;
            if (gl.y < -0.1f) { gl.y = 1.1f; gl.x = rnd(0, 1); gl.digit = static_cast<int>(rnd(0, 9.99f)); }
        }
        const float tw = 0.65f + 0.35f * std::sin(t * 0.8f + gl.phase);
        g.text(std::to_string(gl.digit), gl.x * W, gl.y * H, FontId::Mono, gl.size, col::accent.alpha(gl.alpha * tw));
    }
}

void Confetti::burst(float width, int count) {
    static const Color palette[] = {col::good, col::accent, col::warn, col::accent2, Color(255, 255, 255)};
    for (int i = 0; i < count; ++i) {
        Piece p;
        p.x = rnd(0, width);
        p.y = rnd(-420.f, -20.f);
        p.vx = rnd(-60.f, 60.f);
        p.vy = rnd(120.f, 380.f);
        p.angle = rnd(0, 6.28f);
        p.spin = rnd(-6.f, 6.f);
        p.w = rnd(6.f, 12.f);
        p.h = rnd(10.f, 20.f);
        p.color = palette[static_cast<std::size_t>(rnd(0, 4.99f))];
        pieces_.push_back(p);
    }
}

void Confetti::update(float dt, float height) {
    for (auto& p : pieces_) {
        p.vy += 160.f * dt;
        p.vy = std::min(p.vy, 420.f);
        p.x += (p.vx + 40.f * std::sin(p.y * 0.02f)) * dt;
        p.y += p.vy * dt;
        p.angle += p.spin * dt;
    }
    std::erase_if(pieces_, [height](const Piece& p) { return p.y > height + 40.f; });
}

void Confetti::draw(Gfx& g) const {
    for (const auto& p : pieces_) g.rotatedQuad(p.x, p.y, p.w * std::fabs(std::cos(p.angle * 0.7f)) + 2.f, p.h, p.angle, p.color.alpha(0.9f));
}

}  // namespace bc::ui
