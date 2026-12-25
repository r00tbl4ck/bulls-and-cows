// Framework-free unit tests for the game logic (src/core). Exit code 0 = all passed.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <set>
#include <stdexcept>

#include "core/Code.h"
#include "core/Game.h"
#include "core/Settings.h"

using namespace bc;

static int g_checks = 0, g_failed = 0;
#define CHECK(cond)                                                                      \
    do {                                                                                 \
        ++g_checks;                                                                      \
        if (!(cond)) {                                                                   \
            ++g_failed;                                                                  \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond);                  \
        }                                                                                \
    } while (0)

static Code C(const char* s) {
    Code c;
    fromString(s, c);
    return c;
}

static void testEvaluate() {
    auto ev = evaluate(C("1234"), C("1234"));
    CHECK(ev.correct == 4 && ev.misplaced == 0 && ev.absent == 0);
    ev = evaluate(C("1234"), C("5678"));
    CHECK(ev.correct == 0 && ev.misplaced == 0 && ev.absent == 4);
    ev = evaluate(C("1234"), C("4321"));
    CHECK(ev.correct == 0 && ev.misplaced == 4);
    ev = evaluate(C("4821"), C("4195"));  // the example on the help screen
    CHECK(ev.correct == 1 && ev.misplaced == 1 && ev.absent == 2);
    CHECK(ev.perDigit[0] == DigitStatus::Correct && ev.perDigit[1] == DigitStatus::Misplaced &&
          ev.perDigit[2] == DigitStatus::Absent && ev.perDigit[3] == DigitStatus::Absent);
    // Repeated digits: each secret digit may be matched only once.
    ev = evaluate(C("1123"), C("1111"));
    CHECK(ev.correct == 2 && ev.misplaced == 0 && ev.absent == 2);
    ev = evaluate(C("1123"), C("2111"));
    CHECK(ev.correct == 1 && ev.misplaced == 2 && ev.absent == 1);
    ev = evaluate(C("1122"), C("2211"));
    CHECK(ev.correct == 0 && ev.misplaced == 4);
    ev = evaluate(C("5500"), C("0055"));
    CHECK(ev.misplaced == 4);
    ev = evaluate(C("0000"), C("0001"));
    CHECK(ev.correct == 3 && ev.absent == 1);
    ev = evaluate(C("12"), C("21"));
    CHECK(ev.misplaced == 2);
    bool threw = false;
    try { evaluate(C("123"), C("12")); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    // Counts always add up.
    CodeGenerator rng(7);
    for (int i = 0; i < 2000; ++i) {
        const int n = 2 + rng.below(9);
        const Code s = rng.generate(n, true), g = rng.generate(n, true);
        const auto e = evaluate(s, g);
        CHECK(e.correct + e.misplaced + e.absent == n);
        CHECK(evaluate(s, s).correct == n);
        // symmetry of total matches (bulls+cows) between secret and guess
        const auto e2 = evaluate(g, s);
        CHECK(e.correct == e2.correct && e.misplaced == e2.misplaced);
    }
}

static void testGenerator() {
    CodeGenerator rng(12345);
    for (int n = 1; n <= 10; ++n) {
        for (int k = 0; k < 300; ++k) {
            const Code c = rng.generate(n, false);
            CHECK(static_cast<int>(c.size()) == n);
            std::set<int> seen(c.begin(), c.end());
            CHECK(static_cast<int>(seen.size()) == n);
            CHECK(std::all_of(c.begin(), c.end(), [](auto d) { return d <= 9; }));
        }
    }
    bool sawRepeat = false;
    std::array<int, 10> freq{};
    for (int k = 0; k < 4000; ++k) {
        const Code c = rng.generate(6, true);
        CHECK(c.size() == 6);
        std::set<int> seen(c.begin(), c.end());
        if (seen.size() < 6) sawRepeat = true;
        for (auto d : c) { CHECK(d <= 9); ++freq[d]; }
    }
    CHECK(sawRepeat);
    for (int d = 0; d < 10; ++d) CHECK(std::abs(freq[static_cast<std::size_t>(d)] - 2400) < 300);  // roughly uniform
    // Same seed -> same sequence; different seeds differ.
    CodeGenerator a(99), b(99), c2(100);
    CHECK(a.generate(8, true) == b.generate(8, true));
    CHECK(a.generate(8, true) != c2.generate(8, true));
    bool threw = false;
    try { rng.generate(11, false); } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);
    CodeGenerator os;  // random_device-seeded
    CHECK(os.generate(4, false).size() == 4);
}

static void testValidation() {
    GameSettings s;
    s.digits = 4;
    s.allowRepeats = false;
    s.strictGuesses = true;
    std::vector<Code> hist;
    CHECK(validateGuess(C("1234"), s, hist) == GuessError::None);
    CHECK(validateGuess(C("123"), s, hist) == GuessError::WrongLength);
    CHECK(validateGuess(C("12345"), s, hist) == GuessError::WrongLength);
    CHECK(validateGuess(C("1123"), s, hist) == GuessError::RepeatedDigit);
    s.strictGuesses = false;
    CHECK(validateGuess(C("1123"), s, hist) == GuessError::None);
    s.strictGuesses = true;
    s.allowRepeats = true;
    CHECK(validateGuess(C("1123"), s, hist) == GuessError::None);
    s.allowDuplicateGuesses = false;
    hist.push_back(C("1123"));
    CHECK(validateGuess(C("1123"), s, hist) == GuessError::AlreadyTried);
    CHECK(validateGuess(C("1124"), s, hist) == GuessError::None);
    Code out;
    CHECK(!fromString("12a4", out));
    CHECK(fromString("0042", out) && toString(out) == "0042");
}

static void testGameFlow() {
    GameSettings s;
    s.digits = 4; s.maxAttempts = 3; s.allowRepeats = false;
    Game g(s, true, C("1234"));
    CHECK(!g.secret().has_value());                 // hidden while playing
    CHECK(g.attemptsLeft() == 3 && g.guessCount() == 0);
    auto r = g.submit(C("12"));
    CHECK(r.error == GuessError::WrongLength && g.guessCount() == 0);   // invalid guesses cost nothing
    r = g.submit(C("1123"));
    CHECK(r.error == GuessError::RepeatedDigit && g.guessCount() == 0);
    r = g.submit(C("5678"));
    CHECK(r.error == GuessError::None && r.record->eval.absent == 4 && g.attemptsLeft() == 2);
    CHECK(!g.secret().has_value());
    r = g.submit(C("1243"));
    CHECK(r.record->eval.correct == 2 && r.record->eval.misplaced == 2);
    CHECK(g.state() == GameState::Playing);
    r = g.submit(C("1234"));
    CHECK(g.state() == GameState::Won && g.finished());
    CHECK(g.secret().has_value() && toString(*g.secret()) == "1234");
    CHECK(g.submit(C("1234")).error != GuessError::None);   // finished game rejects guesses
    CHECK(g.guessCount() == 3);

    // Loss by exhausting attempts.
    Game l(s, false, C("1234"));
    l.submit(C("5678")); l.submit(C("5679")); 
    CHECK(l.state() == GameState::Playing);
    l.submit(C("5670"));
    CHECK(l.state() == GameState::Lost && l.lossReason() == LossReason::OutOfAttempts);
    CHECK(toString(*l.secret()) == "1234");
    // Winning on the very last attempt counts as a win.
    Game last(s, false, C("1234"));
    last.submit(C("5678")); last.submit(C("5679")); last.submit(C("1234"));
    CHECK(last.state() == GameState::Won);
}

static void testAttemptLimitsAndLengths() {
    CodeGenerator rng(2024);
    for (int limit : {1, 2, 5, 10, 50}) {
        GameSettings s;
        s.digits = 4; s.maxAttempts = limit; s.allowRepeats = true;
        Game g(s, false, C("0000"));
        for (int i = 0; i < limit; ++i) {
            CHECK(g.state() == GameState::Playing);
            CHECK(g.attemptsLeft() == limit - i);
            g.submit(C("1111"));
        }
        CHECK(g.state() == GameState::Lost && g.attemptsLeft() == 0);
    }
    // Every length, with and without repeats, can be played to a win.
    for (int n = GameSettings::kMinDigits; n <= GameSettings::kMaxDigits; ++n) {
        for (bool rep : {false, true}) {
            GameSettings s;
            s.digits = n; s.allowRepeats = rep; s.maxAttempts = 5;
            Game g(s, true, rng);
            CHECK(g.rules().digits == n);
            // Find the secret by peeking through a lost clone (same seed unavailable) -> brute force per digit.
            // Instead exercise: lose, then check the revealed secret has the right shape.
            for (int i = 0; i < 5; ++i) {
                Code guess;
                std::array<bool, 10> used{};
                for (int k = 0; k < n; ++k) {
                    int d = rng.below(10);
                    while (!rep && used[static_cast<std::size_t>(d)]) d = (d + 1) % 10;
                    used[static_cast<std::size_t>(d)] = true;
                    guess.push_back(static_cast<std::uint8_t>(d));
                }
                g.submit(guess);
                if (g.finished()) break;
            }
            if (g.finished()) {
                const Code sec = *g.secret();
                CHECK(static_cast<int>(sec.size()) == n);
                if (!rep) CHECK(std::set<int>(sec.begin(), sec.end()).size() == sec.size());
                // Replaying the secret in a fresh game with the same secret wins at once.
                Game w(s, false, sec);
                w.submit(sec);
                CHECK(w.state() == GameState::Won);
            }
        }
    }
}

static void testUnlimited() {
    GameSettings s;
    s.digits = 3; s.unlimitedAttempts = true; s.maxAttempts = 1; s.allowRepeats = true;
    Game g(s, false, C("123"));
    for (int i = 0; i < 200; ++i) g.submit(C("999"));
    CHECK(g.state() == GameState::Playing && g.attemptsLeft() == -1 && g.guessCount() == 200);
    g.submit(C("123"));
    CHECK(g.state() == GameState::Won);
}

static void testDuplicateGuessSetting() {
    GameSettings s;
    s.digits = 3; s.allowRepeats = true; s.allowDuplicateGuesses = false; s.unlimitedAttempts = true;
    Game g(s, false, C("123"));
    CHECK(g.submit(C("456")).error == GuessError::None);
    CHECK(g.submit(C("456")).error == GuessError::AlreadyTried);
    CHECK(g.guessCount() == 1);
}

static void testTimer() {
    GameSettings s;
    s.digits = 3; s.timeLimitSeconds = 10; s.unlimitedAttempts = true;
    Game g(s, false, C("123"));
    CHECK(g.timeLeft() > 9.9);
    g.tick(4.0);
    CHECK(g.state() == GameState::Playing && std::fabs(g.timeLeft() - 6.0) < 1e-9);
    g.tick(6.5);
    CHECK(g.state() == GameState::Lost && g.lossReason() == LossReason::OutOfTime && g.timeLeft() == 0.0);
    CHECK(g.secret().has_value());
    g.tick(5.0);  // no effect once finished
    CHECK(g.elapsed() == 10.0);
    GameSettings none;
    Game u(none, false, C("1234"));
    u.tick(1000.0);
    CHECK(u.state() == GameState::Playing && u.timeLeft() < 0);
}

static void testHints() {
    GameSettings s;
    s.digits = 4; s.hintsPerGame = 5; s.unlimitedAttempts = true;
    for (std::uint32_t seed = 1; seed <= 50; ++seed) {
        Game g(s, true, C("4821"), seed);
        std::vector<Hint> given;
        CHECK(g.hintsLeft() == 5);
        for (int i = 0; i < 5; ++i) {
            auto h = g.requestHint();
            CHECK(h.has_value());
            if (!h) break;
            // Every hint must be true.
            const Code sec = C("4821");
            switch (h->kind) {
            case Hint::Kind::DigitPresent: CHECK(std::find(sec.begin(), sec.end(), h->digit) != sec.end()); break;
            case Hint::Kind::DigitAbsent: CHECK(std::find(sec.begin(), sec.end(), h->digit) == sec.end()); break;
            case Hint::Kind::PositionDigit: CHECK(sec[static_cast<std::size_t>(h->position)] == h->digit); break;
            }
            CHECK(std::find(given.begin(), given.end(), *h) == given.end());   // never repeated
            given.push_back(*h);
            CHECK(!h->text().empty());
        }
        CHECK(g.hintsLeft() == 0);
        CHECK(!g.requestHint().has_value());
    }
    Game off(s, false, C("4821"));
    CHECK(off.hintsLeft() == 0 && !off.requestHint().has_value());
    GameSettings zero;
    zero.hintsPerGame = 0;
    Game z(zero, true, C("4821"));
    CHECK(!z.requestHint().has_value());
}

static void testStats() {
    SessionStats st;
    CHECK(st.games() == 0 && st.winRate() == 0 && st.averageAttempts() == 0 && st.bestResult() == 0);
    GameSettings s;
    s.digits = 3; s.maxAttempts = 4; s.allowRepeats = true;
    auto play = [&](int wrongGuesses, bool win) {
        Game g(s, false, C("123"));
        for (int i = 0; i < wrongGuesses; ++i) g.submit(C("999"));
        if (win) g.submit(C("123"));
        return g;
    };
    Game unfinished(s, false, C("123"));
    st.record(unfinished);
    CHECK(st.games() == 0);                      // unfinished games are ignored
    st.record(play(2, true));                    // win in 3
    st.record(play(0, true));                    // win in 1
    st.record(play(4, false));                   // loss
    st.record(play(1, true));                    // win in 2
    CHECK(st.games() == 4 && st.wins() == 3 && st.losses() == 1);
    CHECK(std::fabs(st.averageAttempts() - 2.0) < 1e-9);
    CHECK(st.bestResult() == 1);
    CHECK(std::fabs(st.winRate() - 0.75) < 1e-9);
    CHECK(st.currentStreak() == 1 && st.bestStreak() == 2);
    CHECK(st.winsWithGuesses(3) == 1 && st.longestWin() == 3);
    CHECK(st.history().size() == 4 && !st.history()[2].won && st.history()[2].index == 3);
    st.clear();
    CHECK(st.games() == 0 && st.bestResult() == 0);
}

static void testSettings() {
    GameSettings s;
    s.digits = 99; s.maxAttempts = -4; s.hintsPerGame = 77; s.timeLimitSeconds = -3;
    s.normalize();
    CHECK(s.digits == 10 && s.maxAttempts == 1 && s.hintsPerGame == GameSettings::kMaxHints && s.timeLimitSeconds == 0);
    s.digits = 0; s.normalize();
    CHECK(s.digits == GameSettings::kMinDigits);
    for (auto p : {Preset::Easy, Preset::Classic, Preset::Hard, Preset::Expert}) {
        GameSettings g = presetSettings(p);
        GameSettings n = g;
        n.normalize();
        CHECK(g == n);
        CHECK(!g.summary().empty());
    }
    CHECK(formatDuration(0) == "0:00" && formatDuration(65) == "1:05" && formatDuration(600) == "10:00");
    CHECK(std::string(feedbackName(FeedbackMode::Counts)) == "Counts only");
}

int main() {
    testEvaluate();
    testGenerator();
    testValidation();
    testGameFlow();
    testAttemptLimitsAndLengths();
    testUnlimited();
    testDuplicateGuessSetting();
    testTimer();
    testHints();
    testStats();
    testSettings();
    std::printf("%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}
