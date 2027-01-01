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
    if (day == 2) {  // March 31: the love chapter
        const int love = web.findStdRef("1corinthians", 13, 13);
        if (love >= 0) return love;
    }
    const std::string key = "michael " + std::to_string(year) + "-" + std::to_string(day);
    return web.pickByKey(HashStringToInt(key), web.getCandidateIndices(false, allowMature));
}

namespace {
// Small letters, with accents and joined letters spelled out. Other characters
// outside ASCII are kept, one by one, through other(character).
template <typename Other>
std::string FoldWord(const std::string& word, Other other) {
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
        const std::string character = word.substr(i, length);
        auto it = plain.find(character);
        if (it != plain.end()) {
            out += it->second;
        } else if (c >= 'A' && c <= 'Z') {
            out += static_cast<char>(c - 'A' + 'a');
        } else if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
            out += static_cast<char>(c);
        } else {
            out += other(character);
        }
        i += length;
    }
    return out;
}

const char* const kOpenQuote = "\xE2\x80\x9C";    // “
const char* const kCloseQuote = "\xE2\x80\x9D";   // ”
const char* const kOpenSingle = "\xE2\x80\x98";   // ‘
const char* const kCloseSingle = "\xE2\x80\x99";  // ’
const char* const kEnDash = "\xE2\x80\x93";       // –
const char* const kEmDash = "\xE2\x80\x94";       // —

// The length of the long dash at i (–, — or two or more hyphens), or 0.
size_t LongDash(const std::string& text, size_t i) {
    if (text.compare(i, 3, kEnDash) == 0 || text.compare(i, 3, kEmDash) == 0) return 3;
    size_t end = i;
    while (end < text.size() && text[end] == '-') ++end;
    return end - i >= 2 ? end - i : 0;
}
}  // namespace

std::string PlainWord(const std::string& word) {
    return FoldWord(word, [](const std::string&) { return std::string(); });
}

std::string FullWord(const std::string& word) {
    std::string dashed;
    for (size_t i = 0; i < word.size();) {
        const size_t dash = LongDash(word, i);
        dashed += dash ? '-' : word[i];
        i += dash ? dash : 1;
    }
    return FoldWord(dashed, [](const std::string& c) -> std::string {
        if (c == kOpenQuote || c == kCloseQuote) return "\"";
        if (c == kOpenSingle || c == kCloseSingle || c == "`") return "'";
        return c.size() == 1 && std::string(",.;:?!\"'()-").find(c) != std::string::npos ? c : "";
    });
}

std::vector<std::string> SplitWords(const std::string& text) {
    std::vector<std::string> words;
    std::string token, before;
    auto finish = [&]() {
        const bool opens = token.find(kOpenQuote) != std::string::npos ||
                           token.find(kOpenSingle) != std::string::npos || token.find('(') != std::string::npos;
        if (!PlainWord(token).empty()) {
            words.push_back(before + token);
            before.clear();
        } else if (!words.empty() && before.empty() && !opens) {
            words.back() += token;
        } else {
            before += token;
        }
        token.clear();
    };
    for (size_t i = 0; i < text.size();) {
        if (text[i] == ' ' || (text[i] >= '\t' && text[i] <= '\r')) {
            finish();
            ++i;
        } else if (const size_t dash = LongDash(text, i)) {
            token += text.substr(i, dash);
            finish();
            i += dash;
        } else {
            token += text[i++];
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
        if (!words[i].empty() && FullWord(guess[i]) == FullWord(answer[i])) {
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
    std::vector<std::vector<ScoreSquare>> rows;
    for (size_t g = 0; g < guesses.size(); ++g) {
        const auto clues = Clues(g);
        rows.emplace_back();
        for (size_t i = 0; i < clues.size(); ++i) {
            rows.back().push_back({i < guesses[g].size() ? PlainWord(guesses[g][i]) : "", clues[i]});
        }
    }
    return ScorePercent(rows);
}

std::string MichaelGame::ShareText() const {
    std::string out = "Bibirble Michael Event " + date + " " + versionShort + " " +
                      (Won() ? std::to_string(guesses.size()) : std::string("X")) + "/" + std::to_string(kTries) + "\n\n";
    for (size_t g = 0; g < guesses.size(); ++g) {
        for (GuessColor c : Clues(g)) out += EmojiFor(c);
        out += "\n";
    }
    return out + "\nScore: " + std::to_string(Score()) + "%\nCould you beat this score?\nPlay: " +
           GameState::kSiteUrl + "\nDownload: " + GameState::kDownloadUrl;
}

nlohmann::json MichaelGame::ToJson() const {
    return {{"key", key}, {"ref", ref}, {"version", versionId}, {"guesses", guesses}};
}
