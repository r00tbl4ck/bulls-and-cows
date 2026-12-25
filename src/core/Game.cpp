#include "Game.h"

#include <algorithm>
#include <array>

namespace bc {

std::string Hint::text() const {
    switch (kind) {
    case Kind::DigitPresent: return "The code contains a " + std::to_string(digit) + ".";
    case Kind::DigitAbsent: return "There is no " + std::to_string(digit) + " in the code.";
    case Kind::PositionDigit:
        return "Position " + std::to_string(position + 1) + " is the digit " + std::to_string(digit) + ".";
    }
    return {};
}

Game::Game(const GameSettings& rules, bool hintsEnabled, CodeGenerator& rng)
    : rules_(rules), hintsEnabled_(hintsEnabled), hintRng_(static_cast<std::uint32_t>(rng.below(1 << 30))) {
    rules_.normalize();
    secret_ = rng.generate(rules_.digits, rules_.allowRepeats);
}

Game::Game(const GameSettings& rules, bool hintsEnabled, Code secret, std::uint32_t hintSeed)
    : rules_(rules), hintsEnabled_(hintsEnabled), secret_(std::move(secret)), hintRng_(hintSeed) {
    rules_.digits = static_cast<int>(secret_.size());
    rules_.normalize();
}

Game::SubmitResult Game::submit(const Code& guess) {
    SubmitResult r;
    if (finished()) { r.error = GuessError::WrongLength; return r; }
    r.error = validateGuess(guess, rules_, guesses_);
    if (r.error != GuessError::None) return r;

    GuessRecord rec;
    rec.guess = guess;
    rec.eval = evaluate(secret_, guess);
    rec.number = guessCount() + 1;
    guesses_.push_back(guess);
    history_.push_back(std::move(rec));
    r.record = &history_.back();

    if (r.record->eval.correct == rules_.digits) {
        state_ = GameState::Won;
    } else if (!rules_.unlimitedAttempts && guessCount() >= rules_.maxAttempts) {
        state_ = GameState::Lost;
        lossReason_ = LossReason::OutOfAttempts;
    }
    return r;
}

int Game::attemptsLeft() const {
    return rules_.unlimitedAttempts ? -1 : std::max(0, rules_.maxAttempts - guessCount());
}

int Game::hintsLeft() const {
    if (!hintsEnabled_) return 0;
    return std::max(0, rules_.hintsPerGame - static_cast<int>(hints_.size()));
}

std::optional<Hint> Game::requestHint() {
    if (finished() || hintsLeft() <= 0) return std::nullopt;

    // Gather every fact not yet given, then pick one at random.
    std::array<bool, 10> inCode{};
    for (auto d : secret_) inCode[d] = true;
    std::vector<Hint> pool;
    for (int d = 0; d < 10; ++d) {
        Hint h;
        h.digit = d;
        h.kind = inCode[d] ? Hint::Kind::DigitPresent : Hint::Kind::DigitAbsent;
        if (std::find(hints_.begin(), hints_.end(), h) == hints_.end()) pool.push_back(h);
    }
    for (int p = 0; p < rules_.digits; ++p) {
        Hint h;
        h.kind = Hint::Kind::PositionDigit;
        h.position = p;
        h.digit = secret_[p];
        if (std::find(hints_.begin(), hints_.end(), h) == hints_.end()) pool.push_back(h);
    }
    // Drop "present" hints that a positional hint already makes redundant.
    std::vector<Hint> filtered;
    for (const auto& h : pool) {
        bool redundant = false;
        if (h.kind == Hint::Kind::DigitPresent)
            for (const auto& g : hints_)
                if (g.kind == Hint::Kind::PositionDigit && g.digit == h.digit) redundant = true;
        if (!redundant) filtered.push_back(h);
    }
    if (filtered.empty()) return std::nullopt;
    Hint chosen = filtered[static_cast<std::size_t>(hintRng_.below(static_cast<int>(filtered.size())))];
    hints_.push_back(chosen);
    return chosen;
}

void Game::tick(double dt) {
    if (finished() || dt <= 0) return;
    elapsed_ += dt;
    if (rules_.timeLimitSeconds > 0 && elapsed_ >= rules_.timeLimitSeconds) {
        elapsed_ = rules_.timeLimitSeconds;
        state_ = GameState::Lost;
        lossReason_ = LossReason::OutOfTime;
    }
}

double Game::timeLeft() const {
    if (rules_.timeLimitSeconds <= 0) return -1.0;
    return std::max(0.0, rules_.timeLimitSeconds - elapsed_);
}

std::optional<Code> Game::secret() const {
    if (!finished()) return std::nullopt;
    return secret_;
}

// ---------------------------------------------------------------------------

void SessionStats::record(const Game& g) {
    if (!g.finished()) return;
    GameSummary s;
    s.index = games() + 1;
    s.won = g.state() == GameState::Won;
    s.lossReason = g.lossReason();
    s.secret = *g.secret();
    s.guesses = g.guessCount();
    s.hintsUsed = static_cast<int>(g.hints().size());
    s.seconds = static_cast<int>(g.elapsed());
    s.rules = g.rules();
    if (s.won) {
        ++wins_;
        winGuessTotal_ += s.guesses;
        if (best_ == 0 || s.guesses < best_) best_ = s.guesses;
        bestStreak_ = std::max(bestStreak_, ++streak_);
    } else {
        ++losses_;
        streak_ = 0;
    }
    history_.push_back(std::move(s));
}

void SessionStats::clear() { *this = SessionStats{}; }

double SessionStats::winRate() const { return games() ? static_cast<double>(wins_) / games() : 0.0; }

double SessionStats::averageAttempts() const {
    return wins_ ? static_cast<double>(winGuessTotal_) / wins_ : 0.0;
}

int SessionStats::winsWithGuesses(int guesses) const {
    int n = 0;
    for (const auto& h : history_) if (h.won && h.guesses == guesses) ++n;
    return n;
}

int SessionStats::longestWin() const {
    int m = 0;
    for (const auto& h : history_) if (h.won) m = std::max(m, h.guesses);
    return m;
}

} // namespace bc
