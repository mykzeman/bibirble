#pragma once

// Single canonical result color, shared by GameRow (rendering) and GameState
// (guess history / share text). Having exactly one enum here is what keeps the
// web version's gray/grey string-literal mismatch from being able to recur.
// The names come from Wordle; the game shows them as Green = brown (right),
// Yellow = tan (close) and Gray = black (wrong). See Theme::ClueColour.
enum class GuessColor { Gray, Yellow, Green };

// The score as a percentage: a first-try win is 100 and every wrong guess costs
// 10. A game that isn't won scores 0. guesses counts the winning one too. The
// same as calcScore() in Bibirble-web's submit.js.
inline int ScorePercent(int guesses, bool won) {
    return won ? 110 - 10 * guesses : 0;
}
