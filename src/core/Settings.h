#pragma once
// Game rules and user options. Plain data types only: no GUI, no I/O.
// Nothing here is ever written to disk; everything lives for one process.
#include <string>

namespace bc {

/// How much information the game reveals after each guess.
enum class FeedbackMode {
    Full,     ///< Per-digit status: correct place / wrong place / not in code.
    Counts,   ///< Only totals: how many are correct, misplaced and absent.
    Minimal   ///< Only the number of digits in the correct place.
};

/// Rules that shape a single game ("difficulty").
struct GameSettings {
    static constexpr int kMinDigits = 2;
    static constexpr int kMaxDigits = 10;
    static constexpr int kMinAttempts = 1;
    static constexpr int kMaxAttempts = 50;
    static constexpr int kMaxHints = 5;

    int digits = 4;                  ///< Length of the secret code.
    bool allowRepeats = false;       ///< May the secret contain a digit twice?
    bool unlimitedAttempts = false;  ///< Ignore maxAttempts when true.
    int maxAttempts = 10;
    FeedbackMode feedback = FeedbackMode::Full;
    bool strictGuesses = true;       ///< Guesses must obey the same repeat rule as the code.
    bool allowDuplicateGuesses = true; ///< May a previous guess be submitted again?
    int timeLimitSeconds = 0;        ///< 0 = no time limit.
    int hintsPerGame = 2;            ///< 0..kMaxHints (only used when hints are enabled).

    /// Clamp every field into its legal range and fix contradictory combinations.
    void normalize();
    /// Human readable one-line summary, e.g. "4 digits · no repeats · 10 attempts".
    std::string summary() const;
    bool operator==(const GameSettings&) const = default;
};

/// Difficulty presets offered on the settings screen.
enum class Preset { Easy, Classic, Hard, Expert };
GameSettings presetSettings(Preset p);

/// Experience options that do not change the rules.
struct AppOptions {
    bool sound = true;
    int volumePercent = 70;   ///< 0..100
    bool animations = true;
    bool hints = true;
    bool cardsView = false;   ///< Default history view: false = table, true = cards.
};

const char* feedbackName(FeedbackMode m);
const char* feedbackDescription(FeedbackMode m);
std::string formatDuration(int seconds);  ///< "m:ss"

} // namespace bc
