#pragma once
#include <array>
#include <string>
#include <vector>

#include "../Screen.h"
#include "../Widgets.h"
#include "../../core/Game.h"

namespace bc::ui {

/// The play field: code entry, keypad, stats, hints and the guess history.
class GameScreen : public Screen {
public:
    using Screen::Screen;
    /// Prepare for a brand-new game (App::startGame calls this).
    void reset();
    void enter() override;
    void frame(Ui& ui, float dt) override;

private:
    Game& game();
    const Game& game() const;

    // --- Input actions ---
    void typeDigit(Ui& ui, int digit);
    void backspace(Ui& ui);
    void submit(Ui& ui);
    void useHint(Ui& ui);
    void onFinished(Ui& ui);
    void setMessage(const std::string& text, Color color, double now);
    bool slotsFull() const;
    int firstEmpty(int from) const;

    // --- Drawing ---
    void drawHeader(Ui& ui, Rect area);
    void drawChips(Ui& ui, Rect area);
    void drawInput(Ui& ui, Rect area);
    void drawKeypad(Ui& ui, Rect area);
    void drawHints(Ui& ui, Rect area);
    void drawFinished(Ui& ui, Rect area);
    void drawHistory(Ui& ui, Rect area);
    void drawTable(Ui& ui, Rect view);
    void drawCards(Ui& ui, Rect view);
    void drawPause(Ui& ui);
    void drawLegend(Ui& ui, float x, float y);

    struct TileVisual { TileKind kind; float scaleY; float marker; };
    TileVisual visualFor(const Ui& ui, const GuessRecord& rec, double born, int digitIndex) const;
    static float tileWidthFor(float available, int n, float maxW, float gap);
    /// Smooth scrolling + wheel/keyboard input for a scrollable list. Returns the clamped scroll offset.
    float updateScroll(Ui& ui, Rect wheelArea, float viewH, float contentH);
    void drawScrollbar(Ui& ui, Rect view, float contentH) const;

    std::vector<int> slots_;
    std::vector<double> popAt_;
    std::array<double, 10> keyFlash_{};
    int cursor_ = 0;
    double shakeAt_ = -10, msgAt_ = -10, finishedAt_ = -10;
    std::string msg_;
    Color msgColor_ = col::textDim;

    bool cardsView_ = false;
    float scroll_ = 0.f, scrollTarget_ = 0.f;
    bool scrollToEnd_ = true;
    std::vector<double> rowBorn_;
    std::vector<double> pendingReveals_;

    bool paused_ = false, recorded_ = false;
    float finishTimer_ = 0.f;
    int lastWarnSecond_ = -1;
};

}  // namespace bc::ui
