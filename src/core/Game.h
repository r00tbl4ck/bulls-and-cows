#pragma once
// One round of the game plus session-wide statistics. Pure logic, no GUI.
#include <optional>
#include <string>
#include <vector>

#include "Code.h"
#include "Settings.h"

namespace bc {

struct GuessRecord {
    Code guess;
    Evaluation eval;
    int number = 0;  ///< 1-based guess index.
};

enum class GameState { Playing, Won, Lost };
enum class LossReason { None, OutOfAttempts, OutOfTime };

/// A fact the player was given by the hint system.
struct Hint {
    enum class Kind { DigitPresent, DigitAbsent, PositionDigit } kind = Kind::DigitPresent;
    int digit = 0;
    int position = 0;  ///< 0-based, only for PositionDigit.
    std::string text() const;
    bool operator==(const Hint&) const = default;
};

class Game {
public:
    /// Start a new game with a random secret.
    Game(const GameSettings& rules, bool hintsEnabled, CodeGenerator& rng);
    /// Start a game with a known secret (used by tests).
    Game(const GameSettings& rules, bool hintsEnabled, Code secret, std::uint32_t hintSeed = 1);

    struct SubmitResult {
        GuessError error = GuessError::None;
        const GuessRecord* record = nullptr;  ///< Valid when error == None.
    };
    SubmitResult submit(const Code& guess);

    /// Reveal a hint. Returns nullopt if hints are disabled / used up / nothing left to tell.
    std::optional<Hint> requestHint();
    /// Advance the clock; may end the game when a time limit is set.
    void tick(double dtSeconds);

    GameState state() const { return state_; }
    LossReason lossReason() const { return lossReason_; }
    bool finished() const { return state_ != GameState::Playing; }
    const GameSettings& rules() const { return rules_; }
    const std::vector<GuessRecord>& history() const { return history_; }
    const std::vector<Hint>& hints() const { return hints_; }
    int guessCount() const { return static_cast<int>(history_.size()); }
    bool unlimited() const { return rules_.unlimitedAttempts; }
    /// Attempts left; -1 when unlimited.
    int attemptsLeft() const;
    int hintsLeft() const;
    bool hintsEnabled() const { return hintsEnabled_; }
    double elapsed() const { return elapsed_; }
    /// Seconds left on the clock; negative when there is no limit.
    double timeLeft() const;
    /// The secret. Only available once the game is over so the UI can never leak it early.
    std::optional<Code> secret() const;

private:
    GameSettings rules_;
    bool hintsEnabled_;
    Code secret_;
    CodeGenerator hintRng_;
    GameState state_ = GameState::Playing;
    LossReason lossReason_ = LossReason::None;
    std::vector<GuessRecord> history_;
    std::vector<Code> guesses_;
    std::vector<Hint> hints_;
    double elapsed_ = 0.0;
};

/// Result of a finished game, kept for the session history.
struct GameSummary {
    int index = 0;
    bool won = false;
    LossReason lossReason = LossReason::None;
    Code secret;
    int guesses = 0;
    int hintsUsed = 0;
    int seconds = 0;
    GameSettings rules;
};

class SessionStats {
public:
    void record(const Game& finished);  ///< Ignores unfinished games.
    void clear();

    int games() const { return static_cast<int>(history_.size()); }
    int wins() const { return wins_; }
    int losses() const { return losses_; }
    double winRate() const;            ///< 0..1
    double averageAttempts() const;    ///< Over wins only; 0 if none.
    int bestResult() const { return best_; }  ///< Fewest guesses in a win; 0 if none.
    int currentStreak() const { return streak_; }
    int bestStreak() const { return bestStreak_; }
    const std::vector<GameSummary>& history() const { return history_; }
    /// Number of wins that needed exactly @p guesses guesses.
    int winsWithGuesses(int guesses) const;
    int longestWin() const;

private:
    std::vector<GameSummary> history_;
    int wins_ = 0, losses_ = 0, best_ = 0, streak_ = 0, bestStreak_ = 0;
    long long winGuessTotal_ = 0;
};

} // namespace bc
