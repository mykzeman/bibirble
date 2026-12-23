#include "GameState.h"

#include <algorithm>
#include <cstdlib>
#include <set>
#include <sstream>

#include "SeededRandom.h"

namespace {
const char* EmojiFor(GuessColor color) {
    switch (color) {
        // Brown, tan and black. There's no tan square emoji, so tan uses the
        // yellow one, the nearest match (like the web version).
        case GuessColor::Green:  return "\xF0\x9F\x9F\xAB";  // 🟫
        case GuessColor::Yellow: return "\xF0\x9F\x9F\xA8";  // 🟨
        case GuessColor::Gray:
        default:                 return "\xE2\xAC\x9B";      // ⬛
    }
}
}  // namespace

void GameState::Reset(GameMode newMode, int64_t newSeed, bool newHardMode, bool newBookHints, const Verse& verse,
                      Season newSeason) {
    mode = newMode;
    season = newSeason;
    usefulOnly = false;
    seed = newSeed;
    hardMode = newHardMode;
    bookHints = newBookHints;
    currentStage = 0;
    gameOver = false;
    targetVerse = verse;
    history.clear();
}

std::string GameState::BookGroup(const std::string& book, const BibleData& data) const {
    return hardMode ? BibleData::getBookAuthor(book) : data.getBookArea(book);
}

std::string GameState::CheckHardModeViolation(const std::string& bookGuess,
                                               const std::vector<std::string>& digitGuesses,
                                               const BibleData& data) const {
    std::string requiredBook;
    std::string requiredArea;
    std::vector<std::string> requiredGreens(4);
    std::vector<bool> hasRequiredGreen(4, false);
    std::vector<std::string> requiredYellows;

    for (const auto& record : history) {
        if (record.bookColor == GuessColor::Green) {
            requiredBook = record.bookGuess;
        } else if (record.bookColor == GuessColor::Yellow && requiredArea.empty()) {
            requiredArea = BookGroup(record.bookGuess, data);
        }

        for (int i = 0; i < 4 && i < (int)record.digitColors.size(); ++i) {
            if (record.digitColors[i] == GuessColor::Green) {
                requiredGreens[i] = record.digitGuesses[i];
                hasRequiredGreen[i] = true;
            } else if (record.digitColors[i] == GuessColor::Yellow) {
                requiredYellows.push_back(record.digitGuesses[i]);
            }
        }
    }

    if (!requiredBook.empty() && bookGuess != requiredBook) {
        return "Hard mode: your guess must use the previously confirmed book.";
    }
    if (!requiredArea.empty() && BookGroup(bookGuess, data) != requiredArea) {
        return "Hard mode: your guess must have the same author as the previously hinted book.";
    }
    for (int i = 0; i < 4; ++i) {
        if (hasRequiredGreen[i] && digitGuesses[i] != requiredGreens[i]) {
            return "Hard mode: your guess must keep previously revealed digits in the same positions.";
        }
    }
    for (const auto& yellowDigit : requiredYellows) {
        if (std::find(digitGuesses.begin(), digitGuesses.end(), yellowDigit) == digitGuesses.end()) {
            return "Hard mode: your guess must include previously revealed digits (tan hints).";
        }
    }

    int chapter = std::atoi((digitGuesses[0] + digitGuesses[1]).c_str());
    int verseNum = std::atoi((digitGuesses[2] + digitGuesses[3]).c_str());
    if (!data.verseExists(bookGuess, chapter, verseNum)) {
        return "Hard mode: guessed verse must exist in the dataset.";
    }

    return "";
}

int GameState::Score() const {
    int squares = 0;
    int halves = 0;  // brown = 2 halves, tan = 1, so it stays in whole numbers
    auto count = [&](GuessColor color) {
        ++squares;
        if (color == GuessColor::Green) halves += 2;
        else if (color == GuessColor::Yellow) halves += 1;
    };
    for (const auto& record : history) {
        count(record.bookColor);
        for (GuessColor color : record.digitColors) count(color);
    }
    if (squares == 0) return 0;
    return (100 * halves + squares) / (2 * squares);  // rounds half up
}

std::string GameState::BuildShareText(const std::string& versionName) const {
    std::vector<std::string> lines;
    for (const auto& record : history) {
        std::string line = EmojiFor(record.bookColor);
        for (GuessColor color : record.digitColors) line += EmojiFor(color);
        lines.push_back(line);
    }
    const bool solved = !history.empty() && history.back().bookColor == GuessColor::Green &&
        std::all_of(history.back().digitColors.begin(), history.back().digitColors.end(),
                    [](GuessColor c) { return c == GuessColor::Green; });

    std::ostringstream out;
    out << "Bibirble ";
    if (mode == GameMode::Daily) out << "Daily " << GetTodayLocalDateString();
    else if (mode == GameMode::Random) out << "Random (seed " << seed << ")";
    else out << "Story";
    if (!versionName.empty()) out << " " << versionName;
    if (season == Season::Christmas) out << " \xF0\x9F\x8E\x84";  // 🎄
    if (season == Season::Lent) out << " \xE2\x9C\x9D\xEF\xB8\x8F";  // ✝️
    out << " " << (solved ? std::to_string(lines.size()) : std::string("X")) << "/7" << (hardMode ? "*" : "");
    out << "\n\n";
    for (const auto& line : lines) out << line << "\n";
    out << "\nScore: " << Score() << "/100\n";
    out << "Could you beat this score?\n";
    out << "Play: " << ShareLink() << "\n";
    out << "Download: " << kDownloadUrl;
    return out.str();
}

std::string GameState::ShareLink() const {
    if (mode != GameMode::Random) return kSiteUrl;
    std::string link = std::string(kSiteUrl) + "/?seed=" + std::to_string(seed);
    if (usefulOnly) link += "&useful=1";
    if (season == Season::Christmas) link += "&christmas=1";
    if (season == Season::Lent) link += "&lent=1";
    return link;
}

std::vector<std::string> GameState::FilterBooksByClues(const std::vector<std::string>& allBooks,
                                                       const BibleData& data) const {
    std::set<std::string> wrongBooks;
    std::set<std::string> grayAreas;
    std::string yellowArea;
    for (const auto& record : history) {
        if (record.bookColor == GuessColor::Green) {
            return {record.bookGuess};
        }
        wrongBooks.insert(record.bookGuess);
        if (record.bookColor == GuessColor::Yellow && yellowArea.empty()) {
            yellowArea = BookGroup(record.bookGuess, data);
        } else if (record.bookColor == GuessColor::Gray) {
            grayAreas.insert(BookGroup(record.bookGuess, data));
        }
    }

    std::vector<std::string> books;
    for (const auto& book : allBooks) {
        if (wrongBooks.count(book)) continue;
        std::string area = BookGroup(book, data);
        if (!yellowArea.empty() ? area != yellowArea : grayAreas.count(area) > 0) continue;
        books.push_back(book);
    }
    return books;
}
