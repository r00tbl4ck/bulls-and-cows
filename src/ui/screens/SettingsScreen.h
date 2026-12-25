#pragma once
#include "../Screen.h"

namespace bc::ui {

class SettingsScreen : public Screen {
public:
    using Screen::Screen;
    void enter() override;
    void frame(Ui& ui, float dt) override;

private:
    float scroll_ = 0.f, scrollTarget_ = 0.f, contentH_ = 0.f;
};

}  // namespace bc::ui
