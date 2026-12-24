#pragma once

#include "UsefulVerses.h"  // UsefulVerseRef

// The 40 days of Lent: from Ash Wednesday to Easter Sunday the Daily walks from
// "to dust you shall return" to the cross and the empty tomb, one verse a day.
// Random games can pick these verses too (the "Lent verses" setting).
//
// One verse per calendar day, in order: 40 days of Lent, the 6 Sundays (which
// aren't counted in the 40, and get a verse of hope) and Easter Sunday.
// Must match LENT_VERSES in Bibirble-web's scripts/lent.js, in the same order.
inline constexpr UsefulVerseRef kLentVerses[] = {
    {"genesis", 3, 19},  // Ash Wednesday: dust to dust
    {"joel", 2, 12},
    {"joel", 2, 13},
    {"psalms", 51, 10},
    {"2corinthians", 5, 17},  // Sunday
    {"matthew", 4, 1},  // Week 1: the wilderness
    {"matthew", 4, 4},
    {"deuteronomy", 8, 2},
    {"matthew", 4, 10},
    {"hebrews", 4, 15},
    {"exodus", 34, 28},
    {"romans", 8, 1},  // Sunday
    {"1john", 1, 9},  // Week 2: turning back to God
    {"isaiah", 1, 18},
    {"psalms", 51, 17},
    {"acts", 3, 19},
    {"luke", 15, 20},
    {"psalms", 32, 5},
    {"john", 11, 25},  // Sunday
    {"matthew", 6, 6},  // Week 3: praying, giving and fasting
    {"matthew", 6, 3},
    {"matthew", 6, 17},
    {"isaiah", 58, 6},
    {"micah", 6, 8},
    {"james", 4, 8},
    {"psalms", 30, 5},  // Sunday
    {"luke", 9, 23},  // Week 4: taking up the cross
    {"mark", 8, 31},
    {"mark", 10, 45},
    {"philippians", 2, 8},
    {"john", 12, 24},
    {"john", 10, 11},
    {"romans", 6, 4},  // Sunday
    {"isaiah", 53, 3},  // Week 5: the suffering servant
    {"isaiah", 53, 5},
    {"isaiah", 53, 6},
    {"psalms", 22, 1},
    {"romans", 5, 8},
    {"zechariah", 9, 9},
    {"john", 12, 13},  // Palm Sunday
    {"mark", 11, 17},  // Holy Week: Monday, the temple
    {"matthew", 22, 37},  // Tuesday, the greatest commandment
    {"matthew", 26, 15},  // Wednesday, thirty pieces of silver
    {"john", 13, 34},  // Maundy Thursday: love one another
    {"john", 19, 30},  // Good Friday: it is finished
    {"matthew", 27, 60},  // Holy Saturday: the tomb
    {"matthew", 28, 6},  // Easter Sunday: He is risen!
};
