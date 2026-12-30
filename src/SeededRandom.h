#pragma once

#include <cstdint>
#include <string>

// Bit-for-bit port of Bibirble-web's scripts/data.js seed algorithm, so the
// daily puzzle and shared seeds land on the exact same verse on both platforms.

// JS: hash = (hash << 5) - hash + charCode; hash |= 0; return Math.abs(hash)
// hash*31 + charCode computed mod 2^32 is equivalent to the JS per-char ToInt32
// wraparound; the final abs() is done in int64 so abs(INT32_MIN) can't overflow.
int64_t HashStringToInt(const std::string& str);

// JS: createSeededRandom(seed) -> xorshift32 generator
class SeededRandom {
public:
    explicit SeededRandom(int64_t seed);
    double Next();

private:
    uint32_t m_value;
};

// JS: mixSeed(seed) -- murmur3 finalizer so nearby seeds (consecutive days,
// seeds 1000 and 1001) pick far-apart verses. Never returns 0.
uint32_t MixSeed(int64_t seed);

// JS: seed text in initGame -- 1-9 digit numbers are used as-is, other text
// is hashed with HashStringToInt.
int64_t SeedFromText(const std::string& text);

// JS: pickIndexFromSeed(seed, length) -- exactly one RNG call on MixSeed(seed)
int PickIndexFromSeed(int64_t seed, int length);

// JS: pickByKey's score -- a verse's score for this seed, from its World
// English Bible reference ("john 3:16"). The highest score wins, so a seed
// picks the same verse in every Bible version, and nearby seeds land on
// unrelated verses: MixSeed(MixSeed(seed) ^ HashStringToInt(key)).
uint32_t VerseScore(int64_t seed, const std::string& key);

// JS: getLocalDateKey() -- YYYY-MM-DD on the player's own calendar, so the
// Daily resets at their own midnight, like Wordle.
std::string GetTodayLocalDateString();

// The same local day as GetTodayLocalDateString, as numbers (month 1-12).
void GetTodayLocalDate(int& year, int& month, int& day);

// The time of year, on the same local day the Daily uses. Matches
// Bibirble-web's scripts/season.js.
enum class Season { None, Christmas, Lent };

// JS: current() -- December 1 to ChristmasLastDay() is Christmas; Ash
// Wednesday to Easter Sunday is Lent.
Season CurrentSeason();

// The season on a given day (month 1-12). CurrentSeason() is today's.
Season SeasonOn(int year, int month, int day);

// JS: christmasLastDay(year) -- the last day of Christmas season in December:
// Christmas Day (25), except in 2026, when it ran on to December 30.
int ChristmasLastDay(int year);

// JS: easterSunday(year) -- Easter Sunday (Western churches).
void EasterSunday(int year, int& month, int& day);

// JS: lentPosition(date) -- days since Ash Wednesday: 0 on Ash Wednesday, 46 on
// Easter Sunday, -1 outside Lent. It's also the Daily's place in kLentVerses.
int LentPosition(int year, int month, int day);

// JS: lentDay(position) -- which of the 40 days it is, or 0 on Sundays, which
// aren't counted.
int LentDay(int position);

// JS: pickChristmasDailyPosition(poolLength, specialPosition, year, day) --
// the December Daily's position in the Christmas verse pool. Every day gets
// a different verse (the pool is shuffled once per year) and Christmas Day
// gets specialPosition (Luke 2:11), unless that is -1.
int PickChristmasDailyPosition(int poolLength, int specialPosition, int year, int day);

// JS: getDailySeed() -- hashStringToInt(getLocalDateKey())
int64_t GetDailySeed();

// Generates a fresh, non-deterministic seed for a blank "Random" seed field.
// JS: Math.floor(Math.random() * 1e9)
int64_t GenerateRandomSeed();
