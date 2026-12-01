#pragma once

#include <wx/colour.h>

#include "GuessColor.h"
#include "SeededRandom.h"

// App colours. All through December they switch to a Christmas look like the
// web version: snowy ivory, with Christmas red buttons and keys. The clue
// colours on the guess boxes never change.
namespace Theme {

// December on the player's own calendar (the same local day the Daily uses),
// checked once when the app starts.
inline bool ChristmasSeason() {
    static const bool on = IsChristmasSeason();
    return on;
}

// Story Mode keeps the usual look all year. BibirbleWindow::ApplyTheme()
// switches this as the player goes in and out of Story Mode.
inline bool& StoryLook() {
    static bool on = false;
    return on;
}

// Whether the Christmas look is showing right now.
inline bool Christmas() {
    return ChristmasSeason() && !StoryLook();
}

inline wxColour Background() {
    return Christmas() ? wxColour(247, 242, 228) : wxColour(234, 229, 159);
}

// Buttons, keys and the keyboard panel.
inline wxColour Accent() {
    return Christmas() ? wxColour(179, 38, 44) : wxColour(200, 100, 50);
}

// Text on Accent().
inline wxColour AccentText() {
    return Christmas() ? wxColour(247, 242, 228) : wxColour(235, 230, 157);
}

// Clue colours for the guess rows, number keys and Story puzzles. Brown:
// right. Tan: close (same area, or in the answer somewhere else). Black:
// wrong. The same as the web version's --clue-* colours in styles.css.
inline wxColour ClueColour(GuessColor c) {
    switch (c) {
        case GuessColor::Green: return wxColour(122, 75, 38);    // brown
        case GuessColor::Yellow: return wxColour(210, 180, 140);  // tan
        case GuessColor::Gray:
        default: return wxColour(28, 28, 28);                     // black
    }
}

// Text on ClueColour(): white on brown and black, dark brown on tan.
inline wxColour ClueTextColour(GuessColor c) {
    return c == GuessColor::Yellow ? wxColour(43, 29, 14) : *wxWHITE;
}

}  // namespace Theme
