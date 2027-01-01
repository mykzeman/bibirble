#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "BibleData.h"
#include "GuessColor.h"

// The Michael Event: Bibirble in reverse. You're given the reference and write
// out the verse, one box per word, in 7 tries; every word turns brown, tan or
// black. The verse can be any verse in the Bible. This is the logic (no wx);
// MichaelScreen draws it. Must match Bibirble-web's scripts/michael.js and
// michaelDay() in scripts/season.js.

// Day 1 to 4 of the event, or 0 outside it, for a moment in UTC seconds. It
// runs March 30 to April 2, New Zealand time, for everyone at the same moment.
// year is set to that moment's year.
int MichaelDay(int64_t utcSeconds, int& year);

// Which verse a day uses: any verse in the World English Bible (web), mature
// ones only with allowMature. March 31 (day 2) is always a verse from
// 1 Corinthians 13, the love chapter. Returns its index.
int PickMichaelVerse(const BibleData& web, int year, int day, bool allowMature);

// Just a word's letters and digits, small: capitals and accents never matter.
std::string PlainWord(const std::string& word);

// A word with its punctuation, as it's compared for brown. Curly quotes count
// as straight ones and every dash as -. Marks that aren't on the Bible keyboard
// (some versions' [brackets]) are left out.
std::string FullWord(const std::string& word);

// Splits text into words at spaces and after long dashes. Punctuation stays
// with its word; a mark on its own joins the word before it, or the word after
// it if it opens something.
std::vector<std::string> SplitWords(const std::string& text);

// Clues for a guess. Brown first: the right word in the right place, punctuation
// and all. Then tan: words that are in the verse somewhere else, or whose
// punctuation is off, each used once. Empty or missing words are black.
std::vector<GuessColor> ScoreWords(const std::vector<std::string>& guess, const std::vector<std::string>& answer);

// One day's game.
struct MichaelGame {
    static constexpr int kTries = 7;

    std::string key;        // "2027-1": the year and day, so an old save is dropped
    std::string ref;        // the World English Bible reference, "john 3:16"
    std::string versionId;  // the Bible version it's played in
    std::string versionShort;
    std::string date;       // "2027-03-30", New Zealand's
    std::string reference;  // "John 3:16"
    std::string text;
    std::vector<std::string> answer;  // the verse's words
    std::vector<std::vector<std::string>> guesses;

    std::vector<GuessColor> Clues(size_t guess) const { return ScoreWords(guesses[guess], answer); }
    bool Won() const;
    bool Over() const { return Won() || static_cast<int>(guesses.size()) >= kTries; }
    int Score() const;
    // Spoiler-free, the same as the web version's michaelShareText().
    std::string ShareText() const;

    // What's saved between visits: key, ref, version and guesses.
    nlohmann::json ToJson() const;
};
