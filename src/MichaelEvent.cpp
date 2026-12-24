#include "MichaelEvent.h"

#include <algorithm>
#include <map>

#include "GameState.h"
#include "SeededRandom.h"

namespace {
const int64_t kDay = 86400;

// Days from 1970-01-01 to March 1 of a year.
int64_t DaysToMarch(int year) {
    const int64_t y = year;
    return y * 365 + y / 4 - y / 100 + y / 400 - 719468;
}

int YearOf(int64_t utcSeconds) {
    int year = static_cast<int>(1970 + utcSeconds / (kDay * 365.2425));
    // January 1 is 306 days after the last March 1.
    while (utcSeconds < (DaysToMarch(year - 1) + 306) * kDay) --year;
    while (utcSeconds >= (DaysToMarch(year) + 306) * kDay) ++year;
    return year;
}
}  // namespace

int MichaelDay(int64_t utcSeconds, int& year) {
    year = YearOf(utcSeconds);
    const int64_t april1 = DaysToMarch(year) + 31;
    const int weekday = static_cast<int>((april1 + 4) % 7);  // 0 = Sunday; 1970-01-01 was a Thursday
    const int firstSunday = 1 + (7 - weekday) % 7;
    // When day k + 1 starts: midnight at the start of March 30 + k. New Zealand
    // leaves daylight time (UTC+13 to UTC+12) on the first Sunday in April.
    auto starts = [&](int k) {
        return (april1 - 2 + k) * kDay - (k - 1 > firstSunday ? 12 : 13) * 3600;
    };
    int day = 0;
    while (day <= 4 && utcSeconds >= starts(day)) ++day;
    return day <= 4 ? day : 0;
}

int PickMichaelVerse(const BibleData& web, int year, int day, bool allowMature) {
    const std::string key = "michael " + std::to_string(year) + "-" + std::to_string(day);
    return web.pickByKey(HashStringToInt(key), web.getCandidateIndices(false, allowMature));
}

std::string PlainWord(const std::string& word) {
    static const std::map<std::string, std::string> plain = {
        {"\xC3\xA6", "ae"}, {"\xC3\x86", "ae"}, {"\xC5\x93", "oe"}, {"\xC5\x92", "oe"},  // æ Æ œ Œ
        {"\xEF\xAC\x81", "fi"}, {"\xEF\xAC\x82", "fl"},                                  // ﬁ ﬂ
        {"\xC3\xBC", "u"}, {"\xC3\x9C", "u"}, {"\xC3\xAF", "i"}, {"\xC3\x8F", "i"},    // ü Ü ï Ï
        {"\xC3\xB6", "o"}, {"\xC3\x96", "o"}, {"\xC3\xAB", "e"}, {"\xC3\x8B", "e"},    // ö Ö ë Ë
    };
    std::string out;
    for (size_t i = 0; i < word.size();) {
        const unsigned char c = static_cast<unsigned char>(word[i]);
        const size_t length = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        if (length > 1) {
            auto it = plain.find(word.substr(i, length));
            if (it != plain.end()) out += it->second;
        } else if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out += static_cast<char>(c);
        }
        i += length;
    }
    return out;
}

std::vector<std::string> SplitWords(const std::string& text) {
    std::vector<std::string> words;
    std::string word;
    auto finish = [&]() {
        if (!PlainWord(word).empty()) words.push_back(word);
        word.clear();
    };
    for (size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (c == ' ' || (c >= '\t' && c <= '\r')) {
            finish();
        } else if (text.compare(i, 2, "--") == 0) {
            finish();
            i += 1;
        } else if (text.compare(i, 3, "\xE2\x80\x93") == 0 || text.compare(i, 3, "\xE2\x80\x94") == 0) {  // – —
            finish();
            i += 2;
        } else {
            word += c;
        }
    }
    finish();
    return words;
}

std::vector<GuessColor> ScoreWords(const std::vector<std::string>& guess, const std::vector<std::string>& answer) {
    std::vector<GuessColor> clues(answer.size(), GuessColor::Gray);
    std::vector<std::string> pool, words;
    for (size_t i = 0; i < answer.size(); ++i) {
        pool.push_back(PlainWord(answer[i]));
        words.push_back(i < guess.size() ? PlainWord(guess[i]) : "");
        if (words[i] == pool[i]) {
            clues[i] = GuessColor::Green;
            pool[i].clear();
        }
    }
    for (size_t i = 0; i < words.size(); ++i) {
        if (clues[i] == GuessColor::Green || words[i].empty()) continue;
        auto at = std::find(pool.begin(), pool.end(), words[i]);
        if (at == pool.end()) continue;
        clues[i] = GuessColor::Yellow;
        at->clear();
    }
    return clues;
}

bool MichaelGame::Won() const {
    if (guesses.empty()) return false;
    const auto clues = Clues(guesses.size() - 1);
    return std::all_of(clues.begin(), clues.end(), [](GuessColor c) { return c == GuessColor::Green; });
}

int MichaelGame::Score() const {
    std::vector<GuessColor> squares;
    for (size_t g = 0; g < guesses.size(); ++g) {
        const auto clues = Clues(g);
        squares.insert(squares.end(), clues.begin(), clues.end());
    }
    return ScoreOutOf100(squares);
}

std::string MichaelGame::ShareText() const {
    std::string out = "Bibirble Michael Event " + date + " " + versionShort + " " +
                      (Won() ? std::to_string(guesses.size()) : std::string("X")) + "/" + std::to_string(kTries) + "\n\n";
    for (size_t g = 0; g < guesses.size(); ++g) {
        for (GuessColor c : Clues(g)) out += EmojiFor(c);
        out += "\n";
    }
    return out + "\nScore: " + std::to_string(Score()) + "/100\nCould you beat this score?\nPlay: " +
           GameState::kSiteUrl + "\nDownload: " + GameState::kDownloadUrl;
}

nlohmann::json MichaelGame::ToJson() const {
    return {{"key", key}, {"ref", ref}, {"version", versionId}, {"guesses", guesses}};
}
