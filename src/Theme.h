#pragma once

#include <wx/colour.h>

#include <ctime>

#include "GuessColor.h"
#include "MichaelEvent.h"
#include "SeededRandom.h"

// App colours. From December 1 to Christmas Day they switch to a Christmas look like the
// web version: snowy ivory, with Christmas red buttons and keys. In Lent they
// turn deep blood red, for the blood of the Lamb. The clue colours on the guess boxes never
// change.
namespace Theme {

// The season on the player's own calendar (the same local day the Daily
// uses), checked once when the app starts.
inline Season SeasonNow() {
    static const Season season = CurrentSeason();
    return season;
}

// The season whose look the app wears: the Michael Event joins in with Lent by
// wearing its look, even in a year when Easter has already been.
inline Season LookNow() {
    static const Season look = [] {
        int year;
        return SeasonNow() == Season::None && MichaelDay(std::time(nullptr), year) ? Season::Lent : SeasonNow();
    }();
    return look;
}

// Story Mode keeps the usual look all year. BibirbleWindow::ApplyTheme()
// switches this as the player goes in and out of Story Mode.
inline bool& StoryLook() {
    static bool on = false;
    return on;
}

// Whether the Christmas or Lent look is showing right now.
inline bool Christmas() {
    return LookNow() == Season::Christmas && !StoryLook();
}
inline bool Lent() {
    return LookNow() == Season::Lent && !StoryLook();
}

inline wxColour Background() {
    if (Lent()) return wxColour(248, 238, 236);
    return Christmas() ? wxColour(247, 242, 228) : wxColour(234, 229, 159);
}

// Buttons, keys and the keyboard panel.
inline wxColour Accent() {
    if (Lent()) return wxColour(122, 12, 24);
    return Christmas() ? wxColour(179, 38, 44) : wxColour(200, 100, 50);
}

// Text on Accent().
inline wxColour AccentText() {
    if (Lent()) return wxColour(248, 238, 236);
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
