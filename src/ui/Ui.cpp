#include "Ui.h"

#include <algorithm>
#include <cmath>

namespace bc::ui {

Ui::Ui(Gfx& g) : gfx(g) {
    handCursor_ = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    arrowCursor_ = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
}

Ui::~Ui() {
    if (handCursor_) SDL_FreeCursor(handCursor_);
    if (arrowCursor_) SDL_FreeCursor(arrowCursor_);
}

std::uint32_t Ui::hash(const char* s) {
    std::uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<unsigned char>(*s)) * 16777619u;
    return h ? h : 1u;
}

Ui::WState& Ui::state(std::uint32_t id) { return states_[id]; }

void Ui::handleEvent(const SDL_Event& e) {
    switch (e.type) {
    case SDL_MOUSEMOTION:
        in.mouse = gfx.fromWindow(e.motion.x, e.motion.y);
        in.moved = true;
        break;
    case SDL_MOUSEBUTTONDOWN:
        if (e.button.button == SDL_BUTTON_LEFT) {
            in.mouse = gfx.fromWindow(e.button.x, e.button.y);
            in.pressed = true;
            in.down = true;
            keyboardNav_ = false;
        }
        break;
    case SDL_MOUSEBUTTONUP:
        if (e.button.button == SDL_BUTTON_LEFT) {
            in.mouse = gfx.fromWindow(e.button.x, e.button.y);
            in.released = true;
            in.down = false;
        }
        break;
    case SDL_MOUSEWHEEL:
        in.wheel += e.wheel.preciseY;
        break;
    case SDL_KEYDOWN:
        in.keys.push_back(e.key.keysym.sym);
        in.shift = (e.key.keysym.mod & KMOD_SHIFT) != 0;
        in.ctrl = (e.key.keysym.mod & KMOD_CTRL) != 0;
        in.alt = (e.key.keysym.mod & KMOD_ALT) != 0;
        break;
    case SDL_WINDOWEVENT:
        if (e.window.event == SDL_WINDOWEVENT_LEAVE) {
            in.mouse = {-1000.f, -1000.f};
            in.down = false;
        }
        break;
    default: break;
    }
}

void Ui::beginFrame(float deltaSeconds) {
    dt = std::min(deltaSeconds, 0.1f);
    time += static_cast<double>(dt);
    order_.clear();
    hasFocusRect_ = false;
    hover_ = false;
    clips_.clear();
    blocked = false;
    focusEnabled = true;
    arrowNav = true;
}

void Ui::endFrame() {
    // Keyboard focus traversal.
    if (focusEnabled && !order_.empty()) {
        int dir = 0;
        if (key(SDLK_TAB)) dir = in.shift ? -1 : 1;
        else if (arrowNav && key(SDLK_DOWN)) dir = 1;
        else if (arrowNav && key(SDLK_UP)) dir = -1;
        if (dir != 0) {
            keyboardNav_ = true;
            auto it = std::find(order_.begin(), order_.end(), focusId_);
            const int count = static_cast<int>(order_.size());
            int idx;
            if (it == order_.end()) idx = dir > 0 ? 0 : count - 1;
            else idx = (static_cast<int>(it - order_.begin()) + dir + count) % count;
            focusId_ = order_[static_cast<std::size_t>(idx)];
            if (sound) sound(UiSound::Step);
        }
        // Dropped focus target (widget disappeared): fall back to the first control.
        if (focusId_ != 0 && std::find(order_.begin(), order_.end(), focusId_) == order_.end()) focusId_ = 0;
    }
    if (hover_ != cursorIsHand_) {
        cursorIsHand_ = hover_;
        SDL_Cursor* c = hover_ ? handCursor_ : arrowCursor_;
        if (c) SDL_SetCursor(c);
    }
    // Per-frame input reset.
    in.pressed = in.released = in.moved = false;
    in.wheel = 0.f;
    in.keys.clear();
    if (!in.down) active_ = 0;
}

bool Ui::key(SDL_Keycode k, bool consume) {
    if (blocked || lock) return false;
    auto it = std::find(in.keys.begin(), in.keys.end(), k);
    if (it == in.keys.end()) return false;
    if (consume) in.keys.erase(it);
    return true;
}

bool Ui::hit(Rect r) const {
    if (blocked || lock || !r.contains(in.mouse.x, in.mouse.y)) return false;
    return clips_.empty() || clips_.back().contains(in.mouse.x, in.mouse.y);
}

float Ui::wheelIn(Rect r) {
    if (!hit(r) || in.wheel == 0.f) return 0.f;
    float w = in.wheel;
    in.wheel = 0.f;
    return w;
}

float Ui::approach(float current, float target, float speed) const {
    if (!animations) return target;
    const float k = 1.f - std::exp(-speed * dt);
    return current + (target - current) * k;
}

void Ui::pushClip(Rect r) {
    if (!clips_.empty()) {  // intersect for hit testing
        const Rect& p = clips_.back();
        const float x0 = std::max(r.x, p.x), y0 = std::max(r.y, p.y);
        const float x1 = std::min(r.right(), p.right()), y1 = std::min(r.bottom(), p.bottom());
        r = {x0, y0, std::max(0.f, x1 - x0), std::max(0.f, y1 - y0)};
    }
    clips_.push_back(r);
    gfx.pushClip(r);
}

void Ui::popClip() {
    if (clips_.empty()) return;
    clips_.pop_back();
    gfx.popClip();
}

void Ui::setFocus(const char* id) { focusId_ = hash(id); }
void Ui::clearFocus() { focusId_ = 0; }

bool Ui::registerFocusable(std::uint32_t id, Rect r) {
    if (!focusEnabled || blocked || lock) return false;
    order_.push_back(id);
    if (focusId_ == id) {
        focusRect_ = r;
        hasFocusRect_ = true;
        return true;
    }
    return false;
}

void Ui::panel(Rect r, float radius, Color fill, Color border, bool shadow) {
    if (shadow) gfx.glow(r.offset(0, 6), radius, 26.f, Color(0, 0, 0, 120));
    gfx.fillRRect(r, radius, fill);
    gfx.strokeRRect(r, radius, 1.f, border);
}

// --- Button -----------------------------------------------------------------

bool Ui::button(const char* idStr, Rect r, const std::string& label, ButtonStyle style, bool enabled, float textSize) {
    const std::uint32_t id = hash(idStr);
    WState& s = state(id);
    const bool isFocus = registerFocusable(id, r) && enabled;
    const bool hov = enabled && hit(r);
    if (hov) hover_ = true;
    if (hov && in.pressed) {
        active_ = id;
        if (focusEnabled) focusId_ = id;
        keyboardNav_ = false;
    }
    bool clicked = false;
    if (active_ == id && in.released) {
        if (hov) clicked = true;
        active_ = 0;
    }
    if (isFocus && enabled && (key(SDLK_RETURN) || key(SDLK_KP_ENTER) || key(SDLK_SPACE))) {
        clicked = true;
        s.press = 1.f;
    }
    s.hover = approach(s.hover, (hov || (isFocus && keyboardNav_)) ? 1.f : 0.f, 16.f);
    s.press = approach(s.press, (active_ == id && hov) ? 1.f : 0.f, 30.f);

    const float rad = std::min(14.f, r.h * 0.5f);
    const Rect d = r.scaled(1.f - 0.03f * s.press, 1.f - 0.03f * s.press);
    const float dis = enabled ? 1.f : 0.38f;
    Color txt = col::text;
    switch (style) {
    case ButtonStyle::Primary: {
        if (enabled) gfx.glow(d, rad, 22.f, col::accent.alpha(0.10f + 0.30f * s.hover));
        Color base = mix(col::accent, Color(190, 245, 255), s.hover * 0.35f);
        gfx.fillRRect(d, rad, base.fade(dis));
        gfx.fillRRect(Rect{d.x, d.y, d.w, d.h * 0.5f}, rad, Color(255, 255, 255, 22).fade(dis));
        txt = col::onAccent;
        break;
    }
    case ButtonStyle::Secondary:
        gfx.fillRRect(d, rad, mix(col::panel2, col::panel3, s.hover).fade(dis));
        if (s.hover > 0.01f) gfx.glow(d, rad, 16.f, col::accent.alpha(0.16f * s.hover));
        gfx.strokeRRect(d, rad, 1.2f, mix(col::border, col::accent, s.hover * 0.8f).fade(dis));
        break;
    case ButtonStyle::Ghost:
        gfx.fillRRect(d, rad, Color(255, 255, 255, static_cast<std::uint8_t>(22.f * s.hover)));
        txt = mix(col::textDim, col::text, s.hover);
        break;
    case ButtonStyle::Danger:
        gfx.fillRRect(d, rad, col::bad.alpha(0.06f + 0.16f * s.hover).fade(dis));
        gfx.strokeRRect(d, rad, 1.2f, col::bad.alpha(0.55f + 0.4f * s.hover).fade(dis));
        txt = mix(Color(255, 140, 160), col::text, s.hover);
        break;
    }
    if (isFocus && keyboardNav_) gfx.strokeRRect(d.grow(4), rad + 3, 2.f, col::accent);
    const FontId f = style == ButtonStyle::Primary ? FontId::Bold : FontId::Regular;
    const float fs = gfx.fitSize(label, f, textSize, d.w - 20.f);
    gfx.text(label, d.cx(), d.cy() + 1.f, style == ButtonStyle::Ghost ? FontId::Regular : FontId::Bold, fs, txt.fade(dis), Align::Center);
    if (clicked && sound) sound(UiSound::Click);
    return clicked;
}

// --- Toggle -----------------------------------------------------------------

bool Ui::toggle(const char* idStr, Rect r, bool& value, bool enabled) {
    const std::uint32_t id = hash(idStr);
    WState& s = state(id);
    const bool isFocus = registerFocusable(id, r) && enabled;
    const bool hov = enabled && hit(r.grow(6));
    if (hov) hover_ = true;
    bool changed = false;
    if (hov && in.pressed) {
        value = !value;
        changed = true;
        if (focusEnabled) focusId_ = id;
        keyboardNav_ = false;
    }
    if (isFocus && (key(SDLK_RETURN) || key(SDLK_KP_ENTER) || key(SDLK_SPACE))) { value = !value; changed = true; }
    if (isFocus && key(SDLK_LEFT) && value) { value = false; changed = true; }
    if (isFocus && key(SDLK_RIGHT) && !value) { value = true; changed = true; }
    s.aux = approach(s.aux, value ? 1.f : 0.f, 18.f);
    s.hover = approach(s.hover, hov ? 1.f : 0.f, 16.f);
    const float dis = enabled ? 1.f : 0.4f;
    const float rad = r.h * 0.5f;
    if (s.aux > 0.02f) gfx.glow(r, rad, 14.f, col::accent.alpha(0.25f * s.aux).fade(dis));
    gfx.fillRRect(r, rad, mix(col::panel3, col::accent.alpha(0.9f), s.aux).fade(dis));
    gfx.strokeRRect(r, rad, 1.2f, mix(col::border, col::accent, std::max(s.aux, s.hover * 0.6f)).fade(dis));
    const float kr = r.h - 8.f;
    const float kx = r.x + 4.f + (r.w - kr - 8.f) * s.aux;
    gfx.fillRRect(Rect{kx, r.y + 4.f, kr, kr}, kr * 0.5f, mix(col::textDim, Color(255, 255, 255), s.aux).fade(dis));
    if (isFocus && keyboardNav_) gfx.strokeRRect(r.grow(4), rad + 3, 2.f, col::accent);
    if (changed && sound) sound(UiSound::Toggle);
    return changed;
}

// --- Stepper ----------------------------------------------------------------

int Ui::repeatButton(std::uint32_t id, std::uint32_t focusOwner, Rect r, const std::string& label, bool enabled) {
    WState& s = state(id);
    const bool hov = enabled && hit(r);
    if (hov) hover_ = true;
    int fired = 0;
    if (hov && in.pressed) {
        active_ = id;
        activeSince_ = lastRepeat_ = time;
        if (focusEnabled) focusId_ = focusOwner;
        keyboardNav_ = false;
        fired = 1;
    } else if (active_ == id && in.down && enabled) {
        if (time - activeSince_ > 0.45 && time - lastRepeat_ > 0.07) { lastRepeat_ = time; fired = 1; }
    }
    s.hover = approach(s.hover, hov ? 1.f : 0.f, 16.f);
    s.press = approach(s.press, (active_ == id && in.down) ? 1.f : 0.f, 30.f);
    const float dis = enabled ? 1.f : 0.35f;
    const Rect d = r.scaled(1.f - 0.06f * s.press, 1.f - 0.06f * s.press);
    gfx.fillRRect(d, 10.f, mix(col::panel3, Color(52, 68, 104), s.hover).fade(dis));
    gfx.text(label, d.cx(), d.cy() + 1.f, FontId::Bold, 22.f, mix(col::text, col::accent, s.hover).fade(dis), Align::Center);
    return fired;
}

bool Ui::stepper(const char* idStr, Rect r, int& value, int lo, int hi, const std::string& text, bool enabled) {
    const std::uint32_t id = hash(idStr);
    const bool isFocus = registerFocusable(id, r) && enabled;
    const float dis = enabled ? 1.f : 0.45f;
    gfx.fillRRect(r, 12.f, col::panel2.fade(dis));
    gfx.strokeRRect(r, 12.f, 1.2f, mix(col::border, col::accent, isFocus && keyboardNav_ ? 1.f : 0.f).fade(dis));
    const float bs = r.h - 10.f;
    const Rect minus{r.x + 5, r.y + 5, bs, bs}, plus{r.right() - 5 - bs, r.y + 5, bs, bs};
    int delta = 0;
    const std::string sid(idStr);
    delta -= repeatButton(hash((sid + "-").c_str()), id, minus, "-", enabled && value > lo);
    delta += repeatButton(hash((sid + "+").c_str()), id, plus, "+", enabled && value < hi);
    if (isFocus) {
        if (key(SDLK_LEFT)) --delta;
        if (key(SDLK_RIGHT)) ++delta;
    }
    gfx.text(text, r.cx(), r.cy() + 1.f, FontId::Mono, gfx.fitSize(text, FontId::Mono, 20.f, r.w - 2 * bs - 20.f),
             col::text.fade(dis), Align::Center);
    const int old = value;
    value = std::clamp(value + delta, lo, hi);
    if (value != old && sound) sound(UiSound::Step);
    return value != old;
}

// --- Segmented control ------------------------------------------------------

bool Ui::segmented(const char* idStr, Rect r, const std::vector<std::string>& options, int& index, bool enabled) {
    const std::uint32_t id = hash(idStr);
    WState& s = state(id);
    const bool isFocus = registerFocusable(id, r) && enabled;
    const int n = static_cast<int>(options.size());
    if (n == 0) return false;
    const float dis = enabled ? 1.f : 0.45f;
    const float seg = (r.w - 8.f) / static_cast<float>(n);
    bool changed = false;
    for (int i = 0; i < n; ++i) {
        const Rect cell{r.x + 4.f + seg * static_cast<float>(i), r.y + 4.f, seg, r.h - 8.f};
        if (enabled && hit(cell)) {
            hover_ = true;
            if (in.pressed && i != index) {
                index = i;
                changed = true;
            }
            if (in.pressed) { if (focusEnabled) focusId_ = id; keyboardNav_ = false; }
        }
    }
    if (isFocus) {
        if (key(SDLK_LEFT) && index > 0) { --index; changed = true; }
        if (key(SDLK_RIGHT) && index < n - 1) { ++index; changed = true; }
    }
    if (s.aux == 0.f && s.hover == 0.f) { s.aux = static_cast<float>(index); s.hover = 1.f; }  // first-frame snap
    s.aux = approach(s.aux, static_cast<float>(index), 16.f);

    gfx.fillRRect(r, std::min(13.f, r.h * 0.5f), col::panel2.fade(dis));
    gfx.strokeRRect(r, std::min(13.f, r.h * 0.5f), 1.2f, mix(col::border, col::accent, isFocus && keyboardNav_ ? 1.f : 0.f).fade(dis));
    const Rect pill{r.x + 4.f + seg * s.aux, r.y + 4.f, seg, r.h - 8.f};
    gfx.glow(pill, 10.f, 14.f, col::accent.alpha(0.20f).fade(dis));
    gfx.fillRRect(pill, std::min(10.f, pill.h * 0.5f), col::accent.fade(dis));
    for (int i = 0; i < n; ++i) {
        const float sel = std::clamp(1.f - std::fabs(s.aux - static_cast<float>(i)), 0.f, 1.f);
        const std::string& label = options[static_cast<std::size_t>(i)];
        const float fs = gfx.fitSize(label, FontId::Bold, 16.f, seg - 12.f);
        gfx.text(label, r.x + 4.f + seg * (static_cast<float>(i) + 0.5f), r.cy() + 1.f, FontId::Bold, fs,
                 mix(col::textDim, col::onAccent, sel).fade(dis), Align::Center);
    }
    if (changed && sound) sound(UiSound::Step);
    return changed;
}

// --- Slider -----------------------------------------------------------------

bool Ui::slider(const char* idStr, Rect r, int& value, int lo, int hi, bool enabled) {
    const std::uint32_t id = hash(idStr);
    WState& s = state(id);
    const bool isFocus = registerFocusable(id, r) && enabled;
    const Rect grab = r.inset(0, -10);
    const bool hov = enabled && hit(grab);
    if (hov) hover_ = true;
    if (hov && in.pressed) {
        active_ = id;
        if (focusEnabled) focusId_ = id;
        keyboardNav_ = false;
    }
    const int old = value;
    const float kr = 11.f;
    const float x0 = r.x + kr, x1 = r.right() - kr;
    if (active_ == id && in.down)
        value = lo + static_cast<int>(std::lround(std::clamp((in.mouse.x - x0) / (x1 - x0), 0.f, 1.f) * static_cast<float>(hi - lo)));
    if (isFocus) {
        if (key(SDLK_LEFT)) value = std::max(lo, value - 5);
        if (key(SDLK_RIGHT)) value = std::min(hi, value + 5);
    }
    const float t = static_cast<float>(value - lo) / static_cast<float>(std::max(1, hi - lo));
    s.hover = approach(s.hover, (hov || active_ == id) ? 1.f : 0.f, 16.f);
    const float dis = enabled ? 1.f : 0.4f;
    const Rect track{r.x, r.cy() - 3.f, r.w, 6.f};
    gfx.fillRRect(track, 3.f, col::panel3.fade(dis));
    gfx.fillRRect(Rect{track.x, track.y, kr + (r.w - 2 * kr) * t, track.h}, 3.f, col::accent.fade(dis));
    const float kx = x0 + (x1 - x0) * t;
    gfx.glow(Rect{kx - kr, r.cy() - kr, 2 * kr, 2 * kr}, kr, 12.f, col::accent.alpha(0.3f * s.hover).fade(dis));
    gfx.fillRRect(Rect{kx - kr, r.cy() - kr, 2 * kr, 2 * kr}, kr, mix(Color(220, 235, 245), Color(255, 255, 255), s.hover).fade(dis));
    if (isFocus && keyboardNav_) gfx.strokeRRect(r.inset(0, -6).grow(4), 12.f, 2.f, col::accent);
    if (value != old && sound) sound(UiSound::Step);
    return value != old;
}

}  // namespace bc::ui
