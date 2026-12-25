#pragma once
#include "Ui.h"

namespace bc {
class App;

namespace ui {

/// One full-window page of the application (menu, settings, gameplay...).
/// Screens are immediate-mode: frame() both updates and draws.
class Screen {
public:
    explicit Screen(App& app) : app_(app) {}
    virtual ~Screen() = default;
    Screen(const Screen&) = delete;
    Screen& operator=(const Screen&) = delete;

    /// Called whenever the screen becomes the active one.
    virtual void enter() {}
    virtual void frame(Ui& ui, float dt) = 0;

protected:
    App& app_;
};

}  // namespace ui
}  // namespace bc
