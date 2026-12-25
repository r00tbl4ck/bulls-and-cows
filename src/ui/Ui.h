#pragma once
// Immediate-mode widget toolkit: input state, focus handling and the controls
// used by every screen (buttons, toggles, steppers, segmented controls, sliders).
#include <SDL.h>

#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

#include "Gfx.h"

namespace bc::ui {

enum class ButtonStyle { Primary, Secondary, Ghost, Danger };
enum class UiSound { Click, Toggle, Step, Back };

struct InputState {
    Vec2 mouse{-1000.f, -1000.f};
    bool down = false;       ///< Left button held.
    bool pressed = false;    ///< Left button went down this frame.
    bool released = false;   ///< Left button went up this frame.
    bool moved = false;
    float wheel = 0.f;       ///< Positive = scroll up.
    std::vector<SDL_Keycode> keys;  ///< Key presses this frame (includes auto-repeat).
    bool shift = false, ctrl = false, alt = false;
};

class Ui {
public:
    explicit Ui(Gfx& g);
    ~Ui();
    Ui(const Ui&) = delete;
    Ui& operator=(const Ui&) = delete;

    Gfx& gfx;
    InputState in;
    bool animations = true;
    bool blocked = false;        ///< While true widgets ignore the mouse and keyboard (set by screens for overlays).
    bool lock = false;           ///< Same, but owned by the application (screen transitions).
    bool focusEnabled = true;    ///< Keyboard focus traversal on/off for the current screen.
    bool arrowNav = true;        ///< Up/Down move focus.
    float dt = 0.f;
    double time = 0.0;
    std::function<void(UiSound)> sound;

    void handleEvent(const SDL_Event& e);
    void beginFrame(float deltaSeconds);
    void endFrame();

    /// True (once) if @p k was pressed this frame. Consumes the event by default.
    bool key(SDL_Keycode k, bool consume = true);
    bool hit(Rect r) const;  ///< Mouse is inside r, not blocked and not clipped away.
    float wheelIn(Rect r);   ///< Wheel delta if the mouse is over r (consumes it).

    // --- Animation helpers ---
    /// Exponential approach used for hover/press animations; snaps when animations are off.
    float approach(float current, float target, float speed) const;

    // --- Focus ---
    void setFocus(const char* id);
    void clearFocus();
    bool keyboardNav() const { return keyboardNav_; }
    bool hasFocusRect() const { return hasFocusRect_; }
    Rect focusRect() const { return focusRect_; }

    // --- Widgets (all return true when the user changed/clicked them) ---
    bool button(const char* id, Rect r, const std::string& label, ButtonStyle style = ButtonStyle::Secondary,
                bool enabled = true, float textSize = 18.f);
    bool toggle(const char* id, Rect r, bool& value, bool enabled = true);
    bool stepper(const char* id, Rect r, int& value, int lo, int hi, const std::string& text,
                 bool enabled = true);
    bool segmented(const char* id, Rect r, const std::vector<std::string>& options, int& index,
                   bool enabled = true);
    bool slider(const char* id, Rect r, int& value, int lo, int hi, bool enabled = true);

    // --- Containers ---
    void panel(Rect r, float radius = 18.f, Color fill = col::panel, Color border = col::border,
               bool shadow = true);
    void pushClip(Rect r);
    void popClip();

    static std::uint32_t hash(const char* s);

private:
    struct WState { float hover = 0, press = 0, aux = 0; };
    WState& state(std::uint32_t id);
    bool registerFocusable(std::uint32_t id, Rect r);
    bool focused(std::uint32_t id) const { return focusEnabled && focusId_ == id; }
    /// Press-and-hold button used by steppers; returns number of activations this frame.
    int repeatButton(std::uint32_t id, std::uint32_t focusOwner, Rect r, const std::string& label, bool enabled);

    std::unordered_map<std::uint32_t, WState> states_;
    std::vector<std::uint32_t> order_;
    std::vector<Rect> clips_;
    std::uint32_t active_ = 0, focusId_ = 0;
    bool keyboardNav_ = false, hasFocusRect_ = false, hover_ = false;
    Rect focusRect_;
    double activeSince_ = 0, lastRepeat_ = 0;
    SDL_Cursor* handCursor_ = nullptr;
    SDL_Cursor* arrowCursor_ = nullptr;
    bool cursorIsHand_ = false;
};

}  // namespace bc::ui
