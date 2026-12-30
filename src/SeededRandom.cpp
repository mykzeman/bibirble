#include "SeededRandom.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <random>
#include <utility>
#include <vector>

int64_t HashStringToInt(const std::string& str) {
    uint32_t hash = 0;
    for (unsigned char c : str) {
        hash = hash * 31u + static_cast<uint32_t>(c);
    }
    int32_t signedHash = static_cast<int32_t>(hash);
    return std::abs(static_cast<int64_t>(signedHash));
}

SeededRandom::SeededRandom(int64_t seed)
    : m_value(static_cast<uint32_t>(seed)) {}

double SeededRandom::Next() {
    m_value ^= m_value << 13;
    m_value ^= m_value >> 17;
    m_value ^= m_value << 5;
    return static_cast<double>(m_value) / 4294967296.0;  // 0x100000000
}

uint32_t MixSeed(int64_t seed) {
    uint32_t h = static_cast<uint32_t>(seed);
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;
    return h ? h : 0x9e3779b9u;  // xorshift gets stuck on 0
}

int64_t SeedFromText(const std::string& text) {
    // Number seeds (like the one shown after a game) are used as-is so a
    // shared seed replays the same verse, matching the web version.
    if (!text.empty() && text.size() <= 9 &&
        text.find_first_not_of("0123456789") == std::string::npos) {
        return std::stoll(text);
    }
    return HashStringToInt(text);
}

int PickIndexFromSeed(int64_t seed, int length) {
    SeededRandom random(MixSeed(seed));
    return static_cast<int>(std::floor(random.Next() * length));
}

uint32_t VerseScore(int64_t seed, const std::string& key) {
    return MixSeed(MixSeed(seed) ^ static_cast<uint32_t>(HashStringToInt(key)));
}

void GetTodayLocalDate(int& year, int& month, int& day) {
    std::time_t t = std::time(nullptr);
    std::tm localTm{};
#if defined(_WIN32)
    localtime_s(&localTm, &t);
#else
    localtime_r(&t, &localTm);
#endif
    year = localTm.tm_year + 1900;
    month = localTm.tm_mon + 1;
    day = localTm.tm_mday;
}

std::string GetTodayLocalDateString() {
    int year, month, day;
    GetTodayLocalDate(year, month, day);
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", year, month, day);
    return std::string(buf);
}

Season CurrentSeason() {
    int year, month, day;
    GetTodayLocalDate(year, month, day);
    return SeasonOn(year, month, day);
}

Season SeasonOn(int year, int month, int day) {
    if (month == 12 && day <= ChristmasLastDay(year)) return Season::Christmas;
    return LentPosition(year, month, day) != -1 ? Season::Lent : Season::None;
}

int ChristmasLastDay(int year) {
    return year == 2026 ? 30 : 25;
}

// The "anonymous Gregorian" method.
void EasterSunday(int year, int& month, int& day) {
    const int a = year % 19, b = year / 100, c = year % 100;
    const int d = b / 4, e = b % 4, f = (b + 8) / 25;
    const int g = (b - f + 1) / 3;
    const int h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4, k = c % 4;
    const int l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int n = h + l - 7 * m + 114;
    month = n / 31;
    day = n % 31 + 1;
}

int LentPosition(int year, int month, int day) {
    auto dayOfYear = [year](int m, int d) {
        static const int before[] = {0, 31, 59, 90, 120, 151, 181, 212, 243, 273, 304, 334};
        const bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        return before[m - 1] + d + (leap && m > 2 ? 1 : 0);
    };
    int easterMonth, easterDay;
    EasterSunday(year, easterMonth, easterDay);
    const int position = 46 + dayOfYear(month, day) - dayOfYear(easterMonth, easterDay);
    return position >= 0 && position <= 46 ? position : -1;
}

int LentDay(int position) {
    if (position < 0 || position % 7 == 4) return 0;  // 4 is the first Sunday
    return position + 1 - (position + 3) / 7;
}

int PickChristmasDailyPosition(int poolLength, int specialPosition, int year, int day) {
    if (day == 25 && specialPosition != -1) return specialPosition;
    std::vector<int> positions;
    for (int k = 0; k < poolLength; ++k) {
        if (k != specialPosition) positions.push_back(k);
    }
    if (positions.empty()) return 0;
    SeededRandom random(MixSeed(HashStringToInt("christmas " + std::to_string(year))));
    for (int k = (int)positions.size() - 1; k > 0; --k) {
        int j = static_cast<int>(std::floor(random.Next() * (k + 1)));
        std::swap(positions[k], positions[j]);
    }
    return positions[(day - 1) % positions.size()];
}

int64_t GetDailySeed() {
    return HashStringToInt(GetTodayLocalDateString());
}

int64_t GenerateRandomSeed() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    std::uniform_int_distribution<int64_t> dis(0, 999999999);
    return dis(gen);
}
