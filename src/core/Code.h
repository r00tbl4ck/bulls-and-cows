#pragma once
// A code is a short sequence of decimal digits (each 0..9).
#include <cstdint>
#include <string>
#include <vector>

#include "Settings.h"

namespace bc {

using Code = std::vector<std::uint8_t>;

/// Status of a single guessed digit.
enum class DigitStatus : std::uint8_t {
    Correct,    ///< Right digit, right position ("bull").
    Misplaced,  ///< Digit exists elsewhere in the code ("cow").
    Absent      ///< Digit is not (or no longer) available in the code.
};

struct Evaluation {
    std::vector<DigitStatus> perDigit;
    int correct = 0;
    int misplaced = 0;
    int absent = 0;
};

/// Score @p guess against @p secret. Both must have the same length.
/// Handles repeated digits with the standard rule: every secret digit can be
/// matched at most once, exact matches take priority.
Evaluation evaluate(const Code& secret, const Code& guess);

std::string toString(const Code& c);
/// Parse a string of digits; returns false if any character is not 0-9.
bool fromString(const std::string& s, Code& out);

/// Random secret code generator (Mersenne twister seeded from std::random_device).
class CodeGenerator {
public:
    CodeGenerator();
    explicit CodeGenerator(std::uint32_t seed);
    Code generate(int digits, bool allowRepeats);
    /// Uniform integer in [0, n).
    int below(int n);
private:
    std::uint32_t next();
    std::uint64_t state_[2];
};

enum class GuessError { None, WrongLength, RepeatedDigit, AlreadyTried };

/// Check a guess against the rules. @p history holds earlier guesses.
GuessError validateGuess(const Code& guess, const GameSettings& rules, const std::vector<Code>& history);
const char* guessErrorMessage(GuessError e, int digits);

} // namespace bc
