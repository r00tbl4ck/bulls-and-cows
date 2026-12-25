#include "Code.h"

#include <algorithm>
#include <array>
#include <random>
#include <stdexcept>

namespace bc {

Evaluation evaluate(const Code& secret, const Code& guess) {
    if (secret.size() != guess.size()) throw std::invalid_argument("evaluate: length mismatch");
    const std::size_t n = secret.size();
    Evaluation ev;
    ev.perDigit.assign(n, DigitStatus::Absent);
    std::array<int, 10> pool{};  // secret digits not matched exactly

    for (std::size_t i = 0; i < n; ++i) {
        if (guess[i] == secret[i]) {
            ev.perDigit[i] = DigitStatus::Correct;
            ++ev.correct;
        } else {
            ++pool.at(secret[i]);
        }
    }
    for (std::size_t i = 0; i < n; ++i) {
        if (ev.perDigit[i] == DigitStatus::Correct) continue;
        if (pool.at(guess[i]) > 0) {
            --pool[guess[i]];
            ev.perDigit[i] = DigitStatus::Misplaced;
            ++ev.misplaced;
        } else {
            ++ev.absent;
        }
    }
    return ev;
}

std::string toString(const Code& c) {
    std::string s;
    s.reserve(c.size());
    for (auto d : c) s.push_back(static_cast<char>('0' + d));
    return s;
}

bool fromString(const std::string& s, Code& out) {
    Code tmp;
    for (char ch : s) {
        if (ch < '0' || ch > '9') return false;
        tmp.push_back(static_cast<std::uint8_t>(ch - '0'));
    }
    out = std::move(tmp);
    return true;
}

CodeGenerator::CodeGenerator() {
    std::random_device rd;
    state_[0] = (static_cast<std::uint64_t>(rd()) << 32) | rd();
    state_[1] = (static_cast<std::uint64_t>(rd()) << 32) | rd();
    if (state_[0] == 0 && state_[1] == 0) state_[1] = 0x9E3779B97F4A7C15ull;
}

CodeGenerator::CodeGenerator(std::uint32_t seed) {
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ull;
    for (auto& s : state_) {  // splitmix64 to spread the seed
        z += 0x9E3779B97F4A7C15ull;
        std::uint64_t x = z;
        x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
        x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
        s = x ^ (x >> 31);
    }
}

// xoroshiro128+
std::uint32_t CodeGenerator::next() {
    std::uint64_t s0 = state_[0], s1 = state_[1];
    const std::uint64_t result = s0 + s1;
    s1 ^= s0;
    state_[0] = ((s0 << 24) | (s0 >> 40)) ^ s1 ^ (s1 << 16);
    state_[1] = (s1 << 37) | (s1 >> 27);
    return static_cast<std::uint32_t>(result >> 32);
}

int CodeGenerator::below(int n) {
    if (n <= 1) return 0;
    // Rejection sampling avoids modulo bias.
    const std::uint32_t limit = UINT32_MAX - (UINT32_MAX % static_cast<std::uint32_t>(n));
    std::uint32_t r;
    do { r = next(); } while (r >= limit);
    return static_cast<int>(r % static_cast<std::uint32_t>(n));
}

Code CodeGenerator::generate(int digits, bool allowRepeats) {
    if (digits < 1 || (!allowRepeats && digits > 10)) throw std::invalid_argument("generate: bad digit count");
    Code c;
    if (allowRepeats) {
        for (int i = 0; i < digits; ++i) c.push_back(static_cast<std::uint8_t>(below(10)));
    } else {
        std::array<std::uint8_t, 10> pool{0, 1, 2, 3, 4, 5, 6, 7, 8, 9};
        for (int i = 0; i < digits; ++i) {  // partial Fisher-Yates
            int j = i + below(10 - i);
            std::swap(pool[i], pool[j]);
            c.push_back(pool[i]);
        }
    }
    return c;
}

GuessError validateGuess(const Code& guess, const GameSettings& rules, const std::vector<Code>& history) {
    if (static_cast<int>(guess.size()) != rules.digits) return GuessError::WrongLength;
    if (rules.strictGuesses && !rules.allowRepeats) {
        std::array<bool, 10> seen{};
        for (auto d : guess) {
            if (d > 9) return GuessError::WrongLength;
            if (seen[d]) return GuessError::RepeatedDigit;
            seen[d] = true;
        }
    }
    if (!rules.allowDuplicateGuesses &&
        std::find(history.begin(), history.end(), guess) != history.end())
        return GuessError::AlreadyTried;
    return GuessError::None;
}

const char* guessErrorMessage(GuessError e, int) {
    switch (e) {
    case GuessError::None: return "";
    case GuessError::WrongLength: return "Fill in every digit before submitting.";
    case GuessError::RepeatedDigit: return "This mode doesn't allow repeated digits.";
    case GuessError::AlreadyTried: return "You already tried that code.";
    }
    return "";
}

} // namespace bc
