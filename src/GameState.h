#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "BibleData.h"
#include "GuessColor.h"
#include "SeededRandom.h"

// The share text's square for a clue: 🟫, 🟨 or ⬛.
const char* EmojiFor(GuessColor color);

enum class GameMode { Daily, Random, Story };

struct GuessRecord {
    std::string bookGuess;
    GuessColor bookColor = GuessColor::Gray;
    std::vector<std::string> digitGuesses;  // c1, c2, v1, v2
    std::vector<GuessColor> digitColors;    // c1, c2, v1, v2
};

// Single source of truth for an in-progress or finished game. Replaces the
// scattered m_targetVerse/m_currentStage/m_gameOver members that used to live
// directly on BibirbleWindow.
class GameState {
public:
    void Reset(GameMode newMode, int64_t newSeed, bool newHardMode, bool newBookHints, const Verse& verse,
               Season newSeason = Season::None);

    GameMode mode = GameMode::Daily;
    int64_t seed = 0;
    bool hardMode = false;
    // Accessibility assist: narrow later rows' book lists using book clues.
    // Works in hard mode too (then it follows authors), like the web version.
    bool bookHints = false;
    // A Christmas or Lent verse game. Share text gets a tree or a cross.
    Season season = Season::None;
    // A "Useful verses only" game. Goes into the share link so it opens the
    // same puzzle. Set by BibirbleWindow after Reset().
    bool usefulOnly = false;
    int currentStage = 0;
    bool gameOver = false;
    Verse targetVerse;
    std::vector<GuessRecord> history;

    // Ports submit.js's hard-mode enforcement: checks a pending guess against
    // clues already given by earlier rows in history, plus dataset existence.
    // Returns a user-facing violation message, or an empty string if the
    // guess is allowed.
    std::string CheckHardModeViolation(const std::string& bookGuess,
                                        const std::vector<std::string>& digitGuesses,
                                        const BibleData& data) const;

    // What a yellow book clue groups by: the book's area, or in hard mode
    // its traditional author ("Moses", "Paul"), like the web version.
    std::string BookGroup(const std::string& book, const BibleData& data) const;

    // The score out of 100: every brown (green) square counts 1 and every tan
    // (yellow) one a half, divided by all the squares in the rows played.
    // Rows never played don't count, so a first-try win is 100. A game
    // that isn't won scores 0. Rounded to a whole number, the same as the web version's calcScore() in submit.js.
    int Score() const;

    // Spoiler-free share text, the same as the web version's: a title line
    // ("Bibirble Daily 2026-11-21 WEB 4/7*"), the Wordle-style emoji grid
    // (🟫/🟨/⬛) for the rows played, the score out of 100, a challenge, a link to play it on
    // bibirble.app (ShareLink()) and a link to download the desktop game
    // (kDownloadUrl). No answer.
    // Immune to the web's gray/grey emoji-key mismatch since there is only
    // ever one GuessColor.
    // versionName: the Bible version's short name ("KJV"), shown in the text.
    std::string BuildShareText(const std::string& versionName) const;

    // bibirble.app, or for a Random game a link that opens the same puzzle
    // there (https://bibirble.app/?seed=42&useful=1, or &christmas=1 or &lent=1), the same as
    // the web version's shareLink() in answer.js. The verse is picked by its
    // World English Bible reference, so it is the same verse in every version.
    std::string ShareLink() const;

    static constexpr const char* kSiteUrl = "https://bibirble.app";
    static constexpr const char* kDownloadUrl = "https://mykzeman.itch.io/bibirble";

    // Book hints: the books from allBooks that still fit the book clues in
    // history. Green keeps only that book, yellow keeps only its area, gray
    // removes its whole area; books already guessed wrong are dropped.
    std::vector<std::string> FilterBooksByClues(const std::vector<std::string>& allBooks,
                                                const BibleData& data) const;
};
