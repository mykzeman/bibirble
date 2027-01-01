#pragma once

#include <vector>

// Single canonical result color, shared by GameRow (rendering) and GameState
// (guess history / share text). Having exactly one enum here is what keeps the
// web version's gray/grey string-literal mismatch from being able to recur.
// The names come from Wordle; the game shows them as Green = brown (right),
// Yellow = tan (close) and Gray = black (wrong). See Theme::ClueColour.
enum class GuessColor { Gray, Yellow, Green };

// The score out of 100: a first-try win is 100 and every wrong guess costs 10.
// The wrong guesses' squares win back up to 9 (brown counts 1, tan a half, out
// of all their squares), so a win in fewer guesses always scores more. A game
// that isn't won (the last row isn't all brown) scores 0. The same as
// calcScore() in Bibirble-web's submit.js.
inline int ScoreOutOf100(const std::vector<std::vector<GuessColor>>& rows) {
    if (rows.empty()) return 0;
    for (GuessColor c : rows.back()) {
        if (c != GuessColor::Green) return 0;
    }
    const int wrongRows = static_cast<int>(rows.size()) - 1;
    int halves = 0;  // brown = 2 halves, tan = 1, so it stays in whole numbers
    int count = 0;
    for (int r = 0; r < wrongRows; ++r) {
        for (GuessColor c : rows[r]) halves += c == GuessColor::Green ? 2 : c == GuessColor::Yellow ? 1 : 0;
        count += static_cast<int>(rows[r].size());
    }
    if (count == 0) return 100;
    return 100 - 10 * wrongRows + (9 * halves + count) / (2 * count);  // rounds half up
}
