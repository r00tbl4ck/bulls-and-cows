#pragma once
// Thin 2D drawing layer over SDL_Renderer.
// All coordinates are in "design units": the window is mapped to a canvas that is
// at least 1280x800 units, so layouts adapt to any window size and DPI.
#include <SDL.h>
#include <SDL_ttf.h>

#include <array>
#include <string>
#include <unordered_map>
#include <vector>

#include "Theme.h"


namespace bc::ui {

enum class FontId { Regular = 0, Bold = 1, Mono = 2 };
enum class Align { Left, Center, Right };

class Gfx {
public:
    Gfx(SDL_Window* window, SDL_Renderer* renderer);
    ~Gfx();
    Gfx(const Gfx&) = delete;
    Gfx& operator=(const Gfx&) = delete;

    /// Call once per frame before drawing: refreshes output size and scale.
    void beginFrame();
    void endFrame();

    float scale() const { return scale_; }
    float width() const { return w_; }    ///< Canvas width in design units.
    float height() const { return h_; }   ///< Canvas height in design units.
    Rect canvas() const { return {0, 0, w_, h_}; }
    /// Convert window-space coordinates (as delivered by SDL events) to design units.
    Vec2 fromWindow(int wx, int wy) const;
    SDL_Renderer* renderer() const { return renderer_; }

    void clear(Color c);
    void fillRect(Rect r, Color c);
    void fillRRect(Rect r, float radius, Color c);
    void strokeRRect(Rect r, float radius, float thickness, Color c);
    /// Soft halo drawn *outside* the rounded rectangle.
    void glow(Rect r, float radius, float spread, Color c);
    void gradientV(Rect r, Color top, Color bottom);
    /// Soft radial light (centre colour fades to transparent at the radius).
    void radialGlow(float cx, float cy, float radius, Color c);
    void line(float x1, float y1, float x2, float y2, float thickness, Color c);
    /// Filled quad rotated by @p angle (radians) around its centre; used for confetti.
    void rotatedQuad(float cx, float cy, float w, float h, float angle, Color c);

    /// y is the vertical centre of the text line when @p vcenter is true, else the top.
    void text(const std::string& s, float x, float y, FontId f, float size, Color c,
              Align a = Align::Left, bool vcenter = true);
    /// Text with extra tracking between letters.
    void textSpaced(const std::string& s, float x, float y, FontId f, float size, float spacing,
                    Color c, Align a = Align::Left);
    Vec2 measure(const std::string& s, FontId f, float size);
    float measureSpaced(const std::string& s, FontId f, float size, float spacing);
    /// Shrink @p size until the text fits in @p maxWidth.
    float fitSize(const std::string& s, FontId f, float size, float maxWidth);

    void pushClip(Rect r);
    void popClip();

    /// Save the current frame buffer as BMP (used by the headless UI test).
    bool saveScreenshot(const std::string& path);

private:
    struct TextEntry { SDL_Texture* tex = nullptr; int w = 0, h = 0; std::uint64_t lastUsed = 0; };
    enum class ShapeKind : int { Fill = 0, Ring = 1, Glow = 2 };
    struct ShapeTex { SDL_Texture* tex = nullptr; int corner = 0; };

    int px(float v) const { return static_cast<int>(std::lround(v * scale_)); }
    TTF_Font* font(FontId f, int pixelSize);
    const TextEntry* textEntry(const std::string& s, FontId f, int pixelSize);
    const ShapeTex& shape(ShapeKind k, int radius, int extra);
    void draw9(const ShapeTex& t, SDL_Rect dst, Color c, bool center);
    void setBlendColor(SDL_Texture* t, Color c);

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    float scale_ = 1.f, w_ = 1280.f, h_ = 800.f;
    int outW_ = 1280, outH_ = 800, winW_ = 1280, winH_ = 800;
    std::uint64_t frame_ = 0;
    std::unordered_map<std::uint64_t, TTF_Font*> fonts_;
    std::unordered_map<std::string, TextEntry> textCache_;
    std::unordered_map<std::uint64_t, ShapeTex> shapeCache_;
    std::vector<SDL_Rect> clips_;
};

}  // namespace bc::ui
