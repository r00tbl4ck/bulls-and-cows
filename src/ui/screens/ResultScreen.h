#pragma once
#include "../Backdrop.h"
#include "../Screen.h"

namespace bc::ui {

/// Win / loss summary with the secret code revealed.
class ResultScreen : public Screen {
public:
    using Screen::Screen;
    void enter() override;
    void frame(Ui& ui, float dt) override;

private:
    double enteredAt_ = -1;
    bool won_ = false;
    Confetti confetti_;
};

}  // namespace bc::ui
