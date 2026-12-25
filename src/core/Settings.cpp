#include "Settings.h"

#include <algorithm>

namespace bc {

void GameSettings::normalize() {
    digits = std::clamp(digits, kMinDigits, kMaxDigits);
    maxAttempts = std::clamp(maxAttempts, kMinAttempts, kMaxAttempts);
    hintsPerGame = std::clamp(hintsPerGame, 0, kMaxHints);
    timeLimitSeconds = std::clamp(timeLimitSeconds, 0, 3600);
    // Without repeats a guess of N digits needs N distinct digits out of ten.
    if (!allowRepeats) digits = std::min(digits, 10);
}

std::string GameSettings::summary() const {
    std::string s = std::to_string(digits) + " digits \xC2\xB7 ";
    s += allowRepeats ? "repeats on" : "no repeats";
    s += " \xC2\xB7 ";
    s += unlimitedAttempts ? "unlimited tries" : std::to_string(maxAttempts) + " tries";
    s += " \xC2\xB7 ";
    s += feedbackName(feedback);
    if (timeLimitSeconds > 0) s += " \xC2\xB7 " + formatDuration(timeLimitSeconds) + " limit";
    return s;
}

GameSettings presetSettings(Preset p) {
    GameSettings g;
    switch (p) {
    case Preset::Easy:
        g.digits = 3; g.allowRepeats = false; g.maxAttempts = 12; g.hintsPerGame = 3;
        g.feedback = FeedbackMode::Full; break;
    case Preset::Classic:
        g.digits = 4; g.allowRepeats = false; g.maxAttempts = 10; g.hintsPerGame = 2;
        g.feedback = FeedbackMode::Full; break;
    case Preset::Hard:
        g.digits = 5; g.allowRepeats = true; g.maxAttempts = 12; g.hintsPerGame = 1;
        g.feedback = FeedbackMode::Counts; break;
    case Preset::Expert:
        g.digits = 6; g.allowRepeats = true; g.maxAttempts = 10; g.hintsPerGame = 0;
        g.feedback = FeedbackMode::Minimal; g.timeLimitSeconds = 300; break;
    }
    g.normalize();
    return g;
}

const char* feedbackName(FeedbackMode m) {
    switch (m) {
    case FeedbackMode::Full: return "Full feedback";
    case FeedbackMode::Counts: return "Counts only";
    case FeedbackMode::Minimal: return "Minimal feedback";
    }
    return "";
}

const char* feedbackDescription(FeedbackMode m) {
    switch (m) {
    case FeedbackMode::Full: return "Every digit is marked: right place, wrong place or not in the code.";
    case FeedbackMode::Counts: return "Only totals are shown - you must work out which digits they belong to.";
    case FeedbackMode::Minimal: return "Only the number of digits in the right place. No misplaced info.";
    }
    return "";
}

std::string formatDuration(int seconds) {
    if (seconds < 0) seconds = 0;
    return std::to_string(seconds / 60) + ":" + (seconds % 60 < 10 ? "0" : "") + std::to_string(seconds % 60);
}

} // namespace bc
