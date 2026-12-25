#include "Gfx.h"

#include <cmath>
#include <cstdio>
#include <stdexcept>

namespace bc::assets {
extern const unsigned char kFontRegular[];
extern const std::size_t kFontRegularSize;
extern const unsigned char kFontBold[];
extern const std::size_t kFontBoldSize;
extern const unsigned char kFontMono[];
extern const std::size_t kFontMonoSize;
}  // namespace bc::assets

namespace bc::ui {

namespace {
SDL_Color toSdl(Color c) { return SDL_Color{c.r, c.g, c.b, c.a}; }
}  // namespace

Gfx::Gfx(SDL_Window* window, SDL_Renderer* renderer) : window_(window), renderer_(renderer) {
    if (TTF_WasInit() == 0 && TTF_Init() != 0)
        throw std::runtime_error(std::string("SDL_ttf init failed: ") + TTF_GetError());
    SDL_SetRenderDrawBlendMode(renderer_, SDL_BLENDMODE_BLEND);
    beginFrame();
}

Gfx::~Gfx() {
    for (auto& [k, e] : textCache_) if (e.tex) SDL_DestroyTexture(e.tex);
    for (auto& [k, s] : shapeCache_) if (s.tex) SDL_DestroyTexture(s.tex);
    for (auto& [k, f] : fonts_) TTF_CloseFont(f);
    TTF_Quit();
}

void Gfx::beginFrame() {
    SDL_GetRendererOutputSize(renderer_, &outW_, &outH_);
    SDL_GetWindowSize(window_, &winW_, &winH_);
    if (outW_ < 1) outW_ = 1;
    if (outH_ < 1) outH_ = 1;
    if (winW_ < 1) winW_ = 1;
    if (winH_ < 1) winH_ = 1;
    scale_ = std::clamp(std::min(static_cast<float>(outW_) / 1280.f, static_cast<float>(outH_) / 800.f), 0.35f, 4.f);
    w_ = static_cast<float>(outW_) / scale_;
    h_ = static_cast<float>(outH_) / scale_;
    ++frame_;
}

void Gfx::endFrame() {
    // Evict text textures that have not been used for a while.
    if (frame_ % 240 == 0 || textCache_.size() > 2000) {
        const std::uint64_t maxAge = textCache_.size() > 2000 ? 30 : 600;
        for (auto it = textCache_.begin(); it != textCache_.end();) {
            if (frame_ - it->second.lastUsed > maxAge) {
                if (it->second.tex) SDL_DestroyTexture(it->second.tex);
                it = textCache_.erase(it);
            } else {
                ++it;
            }
        }
    }
}

Vec2 Gfx::fromWindow(int wx, int wy) const {
    const float sx = static_cast<float>(outW_) / static_cast<float>(winW_);
    const float sy = static_cast<float>(outH_) / static_cast<float>(winH_);
    return {static_cast<float>(wx) * sx / scale_, static_cast<float>(wy) * sy / scale_};
}

void Gfx::clear(Color c) {
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, 255);
    SDL_RenderClear(renderer_);
}

void Gfx::fillRect(Rect r, Color c) {
    SDL_SetRenderDrawColor(renderer_, c.r, c.g, c.b, c.a);
    SDL_Rect d{px(r.x), px(r.y), std::max(0, px(r.x + r.w) - px(r.x)), std::max(0, px(r.y + r.h) - px(r.y))};
    SDL_RenderFillRect(renderer_, &d);
}

// --- Rounded shapes ---------------------------------------------------------

const Gfx::ShapeTex& Gfx::shape(ShapeKind kind, int radius, int extra) {
    const std::uint64_t key = (static_cast<std::uint64_t>(kind) << 40) |
                              (static_cast<std::uint64_t>(radius) << 20) | static_cast<std::uint64_t>(extra);
    auto it = shapeCache_.find(key);
    if (it != shapeCache_.end()) return it->second;

    const int spread = kind == ShapeKind::Glow ? std::max(1, extra) : 0;
    const int thickness = kind == ShapeKind::Ring ? std::max(1, extra) : 0;
    const int c = radius + spread + 1;
    const int n = 2 * c + 1;
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    const float half = static_cast<float>(n) * 0.5f - static_cast<float>(spread);
    const float inner = half - static_cast<float>(radius);
    for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
            const float fx = std::fabs(static_cast<float>(x) + 0.5f - static_cast<float>(n) * 0.5f) - inner;
            const float fy = std::fabs(static_cast<float>(y) + 0.5f - static_cast<float>(n) * 0.5f) - inner;
            const float d = std::hypot(std::max(fx, 0.f), std::max(fy, 0.f)) + std::min(std::max(fx, fy), 0.f) -
                            static_cast<float>(radius);
            float a = 0;
            switch (kind) {
            case ShapeKind::Fill: a = std::clamp(0.5f - d, 0.f, 1.f); break;
            case ShapeKind::Ring:
                a = std::clamp(0.5f - d, 0.f, 1.f) * std::clamp(d + static_cast<float>(thickness) + 0.5f, 0.f, 1.f);
                break;
            case ShapeKind::Glow: {
                const float t = std::clamp(1.f - std::max(d, 0.f) / static_cast<float>(spread), 0.f, 1.f);
                a = d <= 0 ? 0.f : t * t * t;
                break;
            }
            }
            const auto ai = static_cast<std::uint32_t>(std::lround(a * 255.f));
            pixels[static_cast<std::size_t>(y) * static_cast<std::size_t>(n) + static_cast<std::size_t>(x)] =
                (ai << 24) | 0x00FFFFFFu;
        }
    }
    ShapeTex st;
    st.corner = c;
    st.tex = SDL_CreateTexture(renderer_, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, n, n);
    if (st.tex) {
        SDL_UpdateTexture(st.tex, nullptr, pixels.data(), n * 4);
        SDL_SetTextureBlendMode(st.tex, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(st.tex, SDL_ScaleModeLinear);
    }
    return shapeCache_.emplace(key, st).first->second;
}

void Gfx::setBlendColor(SDL_Texture* t, Color c) {
    SDL_SetTextureColorMod(t, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(t, c.a);
}

void Gfx::draw9(const ShapeTex& t, SDL_Rect d, Color c, bool center) {
    if (!t.tex || d.w <= 0 || d.h <= 0 || c.a == 0) return;
    setBlendColor(t.tex, c);
    const int cs = t.corner;
    const int cw = std::min(cs, d.w / 2), ch = std::min(cs, d.h / 2);
    auto copy = [&](int sx, int sy, int sw, int sh, int dx, int dy, int dw, int dh) {
        if (dw <= 0 || dh <= 0) return;
        SDL_Rect s{sx, sy, sw, sh}, dd{dx, dy, dw, dh};
        SDL_RenderCopy(renderer_, t.tex, &s, &dd);
    };
    const int rx = d.x + d.w - cw, by = d.y + d.h - ch;
    copy(0, 0, cs, cs, d.x, d.y, cw, ch);
    copy(cs + 1, 0, cs, cs, rx, d.y, cw, ch);
    copy(0, cs + 1, cs, cs, d.x, by, cw, ch);
    copy(cs + 1, cs + 1, cs, cs, rx, by, cw, ch);
    const int mw = d.w - 2 * cw, mh = d.h - 2 * ch;
    copy(cs, 0, 1, cs, d.x + cw, d.y, mw, ch);
    copy(cs, cs + 1, 1, cs, d.x + cw, by, mw, ch);
    copy(0, cs, cs, 1, d.x, d.y + ch, cw, mh);
    copy(cs + 1, cs, cs, 1, rx, d.y + ch, cw, mh);
    if (center) copy(cs, cs, 1, 1, d.x + cw, d.y + ch, mw, mh);
}

void Gfx::fillRRect(Rect r, float radius, Color c) {
    SDL_Rect d{px(r.x), px(r.y), std::max(0, px(r.x + r.w) - px(r.x)), std::max(0, px(r.y + r.h) - px(r.y))};
    const int rp = std::clamp(px(radius), 0, std::min(d.w, d.h) / 2);
    if (rp == 0) { fillRect(r, c); return; }
    draw9(shape(ShapeKind::Fill, rp, 0), d, c, true);
}

void Gfx::strokeRRect(Rect r, float radius, float thickness, Color c) {
    SDL_Rect d{px(r.x), px(r.y), std::max(0, px(r.x + r.w) - px(r.x)), std::max(0, px(r.y + r.h) - px(r.y))};
    const int rp = std::clamp(px(radius), 1, std::max(1, std::min(d.w, d.h) / 2));
    const int t = std::clamp(px(thickness), 1, rp + 1);
    draw9(shape(ShapeKind::Ring, rp, t), d, c, false);
}

void Gfx::glow(Rect r, float radius, float spread, Color c) {
    const int sp = std::max(2, px(spread));
    SDL_Rect d{px(r.x) - sp, px(r.y) - sp, px(r.x + r.w) - px(r.x) + 2 * sp, px(r.y + r.h) - px(r.y) + 2 * sp};
    const int rp = std::clamp(px(radius), 0, std::min(d.w, d.h) / 2);
    draw9(shape(ShapeKind::Glow, rp, sp), d, c, false);
}

void Gfx::gradientV(Rect r, Color top, Color bottom) {
    const float x0 = static_cast<float>(px(r.x)), y0 = static_cast<float>(px(r.y));
    const float x1 = static_cast<float>(px(r.x + r.w)), y1 = static_cast<float>(px(r.y + r.h));
    SDL_Vertex v[4];
    v[0] = {{x0, y0}, toSdl(top), {0, 0}};
    v[1] = {{x1, y0}, toSdl(top), {0, 0}};
    v[2] = {{x0, y1}, toSdl(bottom), {0, 0}};
    v[3] = {{x1, y1}, toSdl(bottom), {0, 0}};
    const int idx[6] = {0, 1, 2, 2, 1, 3};
    SDL_RenderGeometry(renderer_, nullptr, v, 4, idx, 6);
}

void Gfx::radialGlow(float cx, float cy, float radius, Color c) {
    constexpr int kSeg = 48;
    SDL_Vertex v[kSeg + 1];
    int idx[kSeg * 3];
    v[0] = {{cx * scale_, cy * scale_}, toSdl(c), {0, 0}};
    SDL_Color edge = toSdl(c);
    edge.a = 0;
    for (int i = 0; i < kSeg; ++i) {
        const float a = static_cast<float>(i) / kSeg * 6.2831853f;
        v[i + 1] = {{(cx + std::cos(a) * radius) * scale_, (cy + std::sin(a) * radius) * scale_}, edge, {0, 0}};
        idx[i * 3] = 0;
        idx[i * 3 + 1] = i + 1;
        idx[i * 3 + 2] = (i + 1) % kSeg + 1;
    }
    SDL_RenderGeometry(renderer_, nullptr, v, kSeg + 1, idx, kSeg * 3);
}

void Gfx::line(float x1, float y1, float x2, float y2, float thickness, Color c) {
    const float dx = x2 - x1, dy = y2 - y1;
    const float len = std::max(0.0001f, std::hypot(dx, dy));
    const float nx = -dy / len * thickness * 0.5f, ny = dx / len * thickness * 0.5f;
    SDL_Vertex v[4];
    const SDL_Color sc = toSdl(c);
    v[0] = {{(x1 + nx) * scale_, (y1 + ny) * scale_}, sc, {0, 0}};
    v[1] = {{(x1 - nx) * scale_, (y1 - ny) * scale_}, sc, {0, 0}};
    v[2] = {{(x2 + nx) * scale_, (y2 + ny) * scale_}, sc, {0, 0}};
    v[3] = {{(x2 - nx) * scale_, (y2 - ny) * scale_}, sc, {0, 0}};
    const int idx[6] = {0, 1, 2, 2, 1, 3};
    SDL_RenderGeometry(renderer_, nullptr, v, 4, idx, 6);
}

void Gfx::rotatedQuad(float cx, float cy, float w, float h, float angle, Color c) {
    const float ca = std::cos(angle), sa = std::sin(angle);
    const float hx = w * 0.5f, hy = h * 0.5f;
    const float ox[4] = {-hx, hx, -hx, hx}, oy[4] = {-hy, -hy, hy, hy};
    SDL_Vertex v[4];
    for (int i = 0; i < 4; ++i)
        v[i] = {{(cx + ox[i] * ca - oy[i] * sa) * scale_, (cy + ox[i] * sa + oy[i] * ca) * scale_}, toSdl(c), {0, 0}};
    const int idx[6] = {0, 1, 2, 2, 1, 3};
    SDL_RenderGeometry(renderer_, nullptr, v, 4, idx, 6);
}

// --- Text -------------------------------------------------------------------

TTF_Font* Gfx::font(FontId f, int pixelSize) {
    pixelSize = std::max(6, pixelSize);
    const std::uint64_t key = (static_cast<std::uint64_t>(f) << 32) | static_cast<std::uint64_t>(pixelSize);
    auto it = fonts_.find(key);
    if (it != fonts_.end()) return it->second;
    const unsigned char* data = nullptr;
    std::size_t size = 0;
    switch (f) {
    case FontId::Regular: data = assets::kFontRegular; size = assets::kFontRegularSize; break;
    case FontId::Bold: data = assets::kFontBold; size = assets::kFontBoldSize; break;
    case FontId::Mono: data = assets::kFontMono; size = assets::kFontMonoSize; break;
    }
    SDL_RWops* rw = SDL_RWFromConstMem(data, static_cast<int>(size));
    TTF_Font* tf = rw ? TTF_OpenFontRW(rw, 1, pixelSize) : nullptr;
    if (!tf) throw std::runtime_error(std::string("Cannot load embedded font: ") + TTF_GetError());
    TTF_SetFontHinting(tf, TTF_HINTING_LIGHT);
    fonts_[key] = tf;
    return tf;
}

const Gfx::TextEntry* Gfx::textEntry(const std::string& s, FontId f, int pixelSize) {
    if (s.empty()) return nullptr;
    std::string key;
    key.reserve(s.size() + 8);
    key += static_cast<char>('0' + static_cast<int>(f));
    key += std::to_string(pixelSize);
    key += '|';
    key += s;
    auto it = textCache_.find(key);
    if (it != textCache_.end()) {
        it->second.lastUsed = frame_;
        return &it->second;
    }
    TextEntry e;
    SDL_Surface* surf = TTF_RenderUTF8_Blended(font(f, pixelSize), s.c_str(), SDL_Color{255, 255, 255, 255});
    if (surf) {
        e.w = surf->w;
        e.h = surf->h;
        e.tex = SDL_CreateTextureFromSurface(renderer_, surf);
        if (e.tex) {
            SDL_SetTextureBlendMode(e.tex, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(e.tex, SDL_ScaleModeLinear);
        }
        SDL_FreeSurface(surf);
    }
    e.lastUsed = frame_;
    return &textCache_.emplace(std::move(key), e).first->second;
}

Vec2 Gfx::measure(const std::string& s, FontId f, float size) {
    const int p = std::max(6, px(size));
    const TextEntry* e = textEntry(s, f, p);
    if (!e) return {0, static_cast<float>(TTF_FontHeight(font(f, p))) / scale_};
    return {static_cast<float>(e->w) / scale_, static_cast<float>(e->h) / scale_};
}

float Gfx::fitSize(const std::string& s, FontId f, float size, float maxWidth) {
    const float w = measure(s, f, size).x;
    if (w <= maxWidth || w <= 0) return size;
    return std::max(8.f, size * maxWidth / w);
}

void Gfx::text(const std::string& s, float x, float y, FontId f, float size, Color c, Align a, bool vcenter) {
    const int p = std::max(6, px(size));
    const TextEntry* e = textEntry(s, f, p);
    if (!e || !e->tex || c.a == 0) return;
    int dx = px(x), dy = px(y);
    if (a == Align::Center) dx -= e->w / 2;
    else if (a == Align::Right) dx -= e->w;
    if (vcenter) dy -= e->h / 2;
    SDL_Rect d{dx, dy, e->w, e->h};
    setBlendColor(e->tex, c);
    SDL_RenderCopy(renderer_, e->tex, nullptr, &d);
}

namespace {
std::vector<std::string> utf8Chars(const std::string& s) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < s.size();) {
        const unsigned char ch = static_cast<unsigned char>(s[i]);
        const std::size_t len = ch < 0x80 ? 1 : (ch >> 5) == 6 ? 2 : (ch >> 4) == 14 ? 3 : 4;
        out.push_back(s.substr(i, len));
        i += len;
    }
    return out;
}
}  // namespace

float Gfx::measureSpaced(const std::string& s, FontId f, float size, float spacing) {
    float w = 0;
    const auto chars = utf8Chars(s);
    for (std::size_t i = 0; i < chars.size(); ++i) w += measure(chars[i], f, size).x + (i + 1 < chars.size() ? spacing : 0);
    return w;
}

void Gfx::textSpaced(const std::string& s, float x, float y, FontId f, float size, float spacing, Color c, Align a) {
    const float total = measureSpaced(s, f, size, spacing);
    if (a == Align::Center) x -= total * 0.5f;
    else if (a == Align::Right) x -= total;
    for (const auto& ch : utf8Chars(s)) {
        text(ch, x, y, f, size, c, Align::Left, true);
        x += measure(ch, f, size).x + spacing;
    }
}

// --- Clipping & capture -----------------------------------------------------

void Gfx::pushClip(Rect r) {
    SDL_Rect d{px(r.x), px(r.y), std::max(0, px(r.x + r.w) - px(r.x)), std::max(0, px(r.y + r.h) - px(r.y))};
    if (!clips_.empty()) {
        SDL_Rect inter;
        if (!SDL_IntersectRect(&d, &clips_.back(), &inter)) inter = SDL_Rect{0, 0, 0, 0};
        d = inter;
    }
    clips_.push_back(d);
    SDL_RenderSetClipRect(renderer_, &d);
}

void Gfx::popClip() {
    if (clips_.empty()) return;
    clips_.pop_back();
    SDL_RenderSetClipRect(renderer_, clips_.empty() ? nullptr : &clips_.back());
}

bool Gfx::saveScreenshot(const std::string& path) {
    SDL_Surface* surf = SDL_CreateRGBSurfaceWithFormat(0, outW_, outH_, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!surf) return false;
    bool ok = SDL_RenderReadPixels(renderer_, nullptr, SDL_PIXELFORMAT_ARGB8888, surf->pixels, surf->pitch) == 0 &&
              SDL_SaveBMP(surf, path.c_str()) == 0;
    SDL_FreeSurface(surf);
    return ok;
}

}  // namespace bc::ui
