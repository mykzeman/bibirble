#pragma once

#include <map>
#include <string>
#include <vector>

// Single canonical result color, shared by GameRow (rendering) and GameState
// (guess history / share text). Having exactly one enum here is what keeps the
// web version's gray/grey string-literal mismatch from being able to recur.
// The names come from Wordle; the game shows them as Green = brown (right),
// Yellow = tan (close) and Gray = black (wrong). See Theme::ClueColour.
enum class GuessColor { Gray, Yellow, Green };

// One square of a guess, for the score. value is the number guessed, "book" for
// the book, or the word in the Michael Event.
struct ScoreSquare {
    std::string value;
    GuessColor clue;
};

// The score as a percentage: a first-try win is 100 and every wrong guess costs
// 10. Finding the verse's different numbers (and its book) early wins back up to
// 9: each one counts once, however often it's in the reference, and adds to
// every wrong guess it was already found by (brown counts 1, tan a half). So a
// win in fewer guesses always scores more. A game that isn't won (the last row
// isn't all brown) scores 0. The same as calcScore() in
// Bibirble-web's submit.js.
inline int ScorePercent(const std::vector<std::vector<ScoreSquare>>& rows) {
    if (rows.empty()) return 0;
    // Every different number (or word) in the answer: 2 once found, 1 if only tan.
    std::map<std::string, int> found;
    for (const ScoreSquare& square : rows.back()) {
        if (square.clue != GuessColor::Green) return 0;
        found[square.value] = 0;
    }
    const int wrongRows = static_cast<int>(rows.size()) - 1;
    if (wrongRows == 0 || found.empty()) return 100;
    int halves = 0;
    for (int r = 0; r < wrongRows; ++r) {
        for (const ScoreSquare& square : rows[r]) {
            const int points = square.clue == GuessColor::Green ? 2 : square.clue == GuessColor::Yellow ? 1 : 0;
            auto it = found.find(square.value);
            if (it != found.end() && points > it->second) it->second = points;
        }
        for (const auto& item : found) halves += item.second;
    }
    const int count = wrongRows * static_cast<int>(found.size());
    return 100 - 10 * wrongRows + (9 * halves + count) / (2 * count);  // rounds half up
}
