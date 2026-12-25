#pragma once
#include "../Screen.h"

namespace bc::ui {

class HelpScreen : public Screen {
public:
    using Screen::Screen;
    void enter() override;
    void frame(Ui& ui, float dt) override;
};

}  // namespace bc::ui
