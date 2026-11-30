#pragma once

// Single canonical result color, shared by GameRow (rendering) and GameState
// (guess history / share text). Having exactly one enum here is what keeps the
// web version's gray/grey string-literal mismatch from being able to recur.
// The names come from Wordle; the game shows them as Green = brown (right),
// Yellow = tan (close) and Gray = black (wrong). See Theme::ClueColour.
enum class GuessColor { Gray, Yellow, Green };
