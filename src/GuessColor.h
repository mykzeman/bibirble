#pragma once

#include <vector>

// Single canonical result color, shared by GameRow (rendering) and GameState
// (guess history / share text). Having exactly one enum here is what keeps the
// web version's gray/grey string-literal mismatch from being able to recur.
// The names come from Wordle; the game shows them as Green = brown (right),
// Yellow = tan (close) and Gray = black (wrong). See Theme::ClueColour.
enum class GuessColor { Gray, Yellow, Green };

// The score out of 100: every brown (green) square counts 1 and every tan
// (yellow) one a half, divided by all the squares in the rows played. Rounded to
// a whole number. A game that isn't won (the last row isn't all brown) scores 0.
// The same as calcScore() in Bibirble-web's submit.js.
inline int ScoreOutOf100(const std::vector<std::vector<GuessColor>>& rows) {
    if (rows.empty()) return 0;
    for (GuessColor c : rows.back()) {
        if (c != GuessColor::Green) return 0;
    }
    int halves = 0;  // brown = 2 halves, tan = 1, so it stays in whole numbers
    int count = 0;
    for (const auto& row : rows) {
        for (GuessColor c : row) halves += c == GuessColor::Green ? 2 : c == GuessColor::Yellow ? 1 : 0;
        count += static_cast<int>(row.size());
    }
    if (count == 0) return 0;
    return (100 * halves + count) / (2 * count);  // rounds half up
}
