// Story Mode logic tests (no wx). Built by CMake as `story_tests`, run with ctest.
// BIBIRBLE_SOURCE_DIR points at the repo so the real story_map.json can be
// checked too; the Bible versions come from bibles/ (or the embedded copies).
#include "BibleData.h"
#include "GameState.h"
#include "LentVerses.h"
#include "MichaelEvent.h"
#include "StoryMap.h"
#include "StoryProgress.h"
#include "WordPuzzle.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <random>
#include <string>

namespace {
int g_failures = 0;
int g_checks = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

std::string ReadFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    std::ostringstream ss;
    ss << f.rdbuf();
    return ss.str();
}

// Solves every verse of the current run, `guesses` tries each.
PassResult PassRun(StoryProgress& p, const StoryMap& map, const BibleData& bible, int guesses) {
    for (int i = 0; i < StoryProgress::kVersesPerLevel; ++i) p.RecordVerseSolved(guesses);
    return p.RecordPass(map, bible, false);
}

void TestFormulas() {
    StarFormula f;
    CHECK(StarFormula::Parse(json("4x-10"), f) && f.a == 4 && f.b == -10);
    CHECK(f.Eval(2) == 0);      // never below 0
    CHECK(f.Eval(10) == 30);
    CHECK(StarFormula::Parse(json("3x+1"), f) && f.Eval(5) == 16);
    CHECK(StarFormula::Parse(json("x"), f) && f.Eval(7) == 7);
    CHECK(StarFormula::Parse(json(64), f) && f.Eval(100) == 64);
    CHECK(StarFormula::Parse(json("80"), f) && f.Eval(3) == 80);
    CHECK(!StarFormula::Parse(json("lots"), f));

    GuessTiers t{6, 9, 12};
    CHECK(t.StarsFor(3) == 3 && t.StarsFor(6) == 3 && t.StarsFor(7) == 2);
    CHECK(t.StarsFor(12) == 1 && t.StarsFor(13) == 0);
}

void TestRealMap(const BibleData& bible, const std::string& dir) {
    StoryMap map;
    const bool ok = map.LoadFromText(ReadFile(dir + "/story_map.json"), bible);
    for (const auto& e : map.Errors()) std::printf("  map error: %s\n", e.c_str());
    CHECK(ok);
    const auto paths = map.Paths();
    CHECK(paths.size() == 2);   // Old Testament path, and the Gospels -> Acts path
    CHECK(map.FindArea("end-times") && map.FindArea("end-times")->bonusArea);
    const StoryLevel* jericho = map.FindLevel("law.jericho");
    CHECK(jericho && jericho->minStars.Eval(25) == 77);
    CHECK(jericho && jericho->pool.size() > 100);
    // Hard Mode tiers scale by hardModeScale (1.25, rounded up): 6/9/12 -> 8/12/15.
    CHECK(jericho && jericho->hardGuessTiers.tier3 == 8 && jericho->hardGuessTiers.tier1 == 15);

    StoryProgress p;
    p.UpdateUnlocks(map);
    CHECK(p.IsUnlocked("creation.eden") && p.IsUnlocked("messiah.matthew-birth"));
    CHECK(!p.IsUnlocked("creation.fall") && !p.IsUnlocked("end-times.last-days"));
}

const char* kTestMap = R"({
  "regions": [ { "id": "r", "name": "Somewhere", "x": 50, "y": 50 } ],
  "defaults": { "guessStars": { "3": 3, "2": 6, "1": 9 } },
  "areas": [
    { "id": "a", "levels": [
        { "id": "one", "region": "r", "pool": "ruth 1:1-3", "minStars": 0 },
        { "id": "two", "region": "r", "pool": ["ruth 1:4-6", "ruth 2:1"], "minStars": "2x" } ],
      "bonusLevels": [ { "id": "b", "region": "r", "pool": "joel 1:1-3", "requiresStars": 5 } ] },
    { "id": "n", "openFromStart": true, "levels": [ { "id": "one", "region": "r", "pool": "mark 1:1-3" } ] },
    { "id": "end", "bonusArea": true, "unlock": "perfect", "levels": [
        { "id": "e1", "region": "r", "pool": "revelation 1:1-3" }, { "id": "e2", "region": "r", "pool": "revelation 2:1-3" } ] }
  ]
})";

void TestUnlocksAndStars(const BibleData& bible) {
    StoryMap map;
    CHECK(map.LoadFromText(kTestMap, bible));
    std::mt19937 rng(1234);
    StoryProgress p;
    p.UpdateUnlocks(map);
    CHECK(p.UnlockedCount() == 2);  // a.one and n.one
    CHECK(!p.IsUnlocked("a.b"));    // bonus levels stay hidden until unlocked

    // Pass a.one with 1 guess per verse: 3 guess stars + first try + no retry
    // + perfect (the 3-verse pool is all solved) = 6 of 7.
    const StoryLevel* one = map.FindLevel("a.one");
    p.StartRun(*one, bible, false, false, rng);
    std::set<int> drawn(p.Run().verses.begin(), p.Run().verses.end());
    CHECK(drawn.size() == 3);
    PassResult r = PassRun(p, map, bible, 1);
    CHECK(r.earned.guess == 3 && r.earned.firstTry && r.earned.noRetry && r.earned.perfect && !r.earned.hard);
    CHECK(r.best.Total() == 6 && p.TotalStars() == 6);
    CHECK(r.hardModeUnlocked && p.HardModeUnlocked("a.one"));
    // a.two needs 2x = 4 stars at x = 2; the bonus level needs 5.
    CHECK(p.IsUnlocked("a.two") && p.IsUnlocked("a.b"));

    // Fail a.two: the failed verse is kept for the retry, and No retry is lost.
    const StoryLevel* two = map.FindLevel("a.two");
    p.StartRun(*two, bible, false, false, rng);
    const int failedVerse = p.Run().verses[0];
    p.RecordFail();
    CHECK(!p.Run().active && p.Get("a.two")->retryPending && p.Get("a.two")->failedVerse == failedVerse);
    p.StartRun(*two, bible, false, false, rng);
    const auto& v = p.Run().verses;
    CHECK(std::find(v.begin(), v.end(), failedVerse) != v.end());
    r = PassRun(p, map, bible, 3);  // 9 guesses: 1 guess star with tiers 3/6/9
    CHECK(r.earned.guess == 1 && !r.earned.noRetry && !r.earned.firstTry);
    CHECK(!r.earned.perfect && r.perfectTotal == 4 && r.perfectSolved == 3);
    CHECK(!p.Get("a.two")->retryPending);

    // Replaying keeps the best stars per category.
    p.StartRun(*two, bible, false, true, rng);
    r = PassRun(p, map, bible, 6);  // hard tiers scale 3/6/9 -> 4/8/12: 18 guesses = 0
    CHECK(r.earned.hard && r.earned.noRetry && r.earned.guess == 0);
    CHECK(r.best.guess == 1 && r.best.hard && r.best.noRetry);

    // Abandoning a started attempt counts as a retry.
    p.StartRun(*two, bible, false, false, rng);
    p.RecordVerseSolved(2);
    p.StartRun(*one, bible, false, false, rng);
    CHECK(p.Get("a.two")->retryPending);
    p.ClearRun();

    // The bonus area only opens when every regular level has all its stars.
    CHECK(!p.IsUnlocked("end.e1"));
    LevelProgress& full = p.At("a.one");
    full.stars = LevelStars{3, true, true, true, true};
    p.At("a.two").stars = LevelStars{3, true, true, true, true};
    p.UpdateUnlocks(map);
    CHECK(!p.IsUnlocked("end.e1"));  // n.one isn't passed yet
    p.At("n.one").stars = LevelStars{3, true, true, true, true};
    p.At("n.one").passed = true;
    p.UpdateUnlocks(map);
    CHECK(p.IsUnlocked("end.e1") && !p.IsUnlocked("end.e2"));

    // Save and load round trip, including an attempt in progress.
    p.StartRun(*two, bible, false, true, rng);
    p.RecordVerseSolved(4);
    GuessRecord g;
    g.bookGuess = "ruth";
    g.bookColor = GuessColor::Green;
    g.digitGuesses = {"0", "1", "0", "5"};
    g.digitColors = {GuessColor::Green, GuessColor::Green, GuessColor::Gray, GuessColor::Yellow};
    p.Run().currentGuesses.push_back(g);
    StoryProgress loaded;
    loaded.FromJson(p.ToJson(bible), bible);
    CHECK(loaded.TotalStars() == p.TotalStars());
    CHECK(loaded.UnlockedCount() == p.UnlockedCount() && loaded.IsUnlocked("end.e1"));
    CHECK(loaded.Get("a.two")->solved == p.Get("a.two")->solved);
    CHECK(loaded.Run().active && loaded.Run().verses == p.Run().verses);
    CHECK(loaded.Run().solvedCount == 1 && loaded.Run().totalGuesses == 4 && loaded.Run().hardMode);
    CHECK(loaded.Run().currentGuesses.size() == 1 &&
          loaded.Run().currentGuesses[0].digitColors[3] == GuessColor::Yellow);
}

void TestWordPuzzles(const BibleData& bible, const std::string& dir) {
    using G = GuessColor;
    // Wordle colouring, including repeated letters.
    CHECK((ScoreWord("ark", "ark") == std::vector<G>{G::Green, G::Green, G::Green}));
    CHECK((ScoreWord("kar", "ark") == std::vector<G>{G::Yellow, G::Yellow, G::Yellow}));
    CHECK((ScoreWord("llama", "lambs") == std::vector<G>{G::Green, G::Gray, G::Yellow, G::Yellow, G::Gray}));
    CHECK((ScoreWord("eerie", "there") == std::vector<G>{G::Yellow, G::Gray, G::Yellow, G::Gray, G::Green}));

    StoryText t;
    std::string err;
    CHECK(StoryText::Parse("God told Noah to build an {{Ark|A huge boat}} of {{wood}}.", t, err));
    CHECK(t.blanks.size() == 2 && t.blanks[0].answer == "ark" && t.blanks[0].hint == "A huge boat");
    CHECK(t.blanks[1].hint.empty() && t.parts.size() == 3);
    CHECK(t.Render(0) == "God told Noah to build an [ _ _ _ ] of _ _ _ _.");
    CHECK(t.Render(1) == "God told Noah to build an ARK of [ _ _ _ _ ].");
    CHECK(t.Render(2) == "God told Noah to build an ARK of WOOD.");
    CHECK(StoryText::Parse("No puzzles here.", t, err) && t.blanks.empty() && !t.Empty());
    CHECK(StoryText::Parse("", t, err) && t.Empty());
    CHECK(!StoryText::Parse("Oops {{ark", t, err));
    CHECK(!StoryText::Parse("Two words {{burning bush}}", t, err));
    CHECK(!StoryText::Parse("Empty {{|hint}}", t, err));
    CHECK(DefaultHint("manna") == "It starts with M and has 5 letters.");

    // Hard mode: greens stay put, yellows (and greens) must be reused.
    std::vector<WordGuess> hist = {{"night", ScoreWord("night", "light")}};   // N gray, IGHT green
    CHECK(WordHardModeViolation(hist, "sight").empty());
    CHECK(WordHardModeViolation(hist, "light").empty());
    CHECK(WordHardModeViolation(hist, "lithe") == "Hard mode: keep the green G in spot 3.");
    CHECK(WordHardModeViolation(hist, "eight").empty());  // keeps all the greens
    CHECK(WordHardModeViolation(hist, "tight").empty());
    CHECK(!WordHardModeViolation(hist, "bough").empty());
    std::vector<WordGuess> hist2 = {{"steal", ScoreWord("steal", "light")}};  // T and L yellow
    CHECK(WordHardModeViolation(hist2, "light").empty());
    CHECK(WordHardModeViolation(hist2, "night") == "Hard mode: your guess must use the L you found.");
    CHECK(WordHardModeViolation({}, "anything").empty());

    // The real word list: dictionary words yes, capitalised names no.
    WordList words;
    words.Load(ReadFile(dir + "/data/words.txt"));
    CHECK(words.Size() > 50000);
    CHECK(words.Contains("ark") && words.Contains("manna") && words.Contains("light"));
    CHECK(!words.Contains("noah"));
    words.Load("Noah\nmoses\n");  // capitalised lines are names, so skipped
    CHECK(!words.Contains("noah") && words.Contains("moses"));

    // Every level of the real map sits in a region on the map picture.
    {
        StoryMap real;
        CHECK(real.LoadFromText(ReadFile(dir + "/story_map.json"), bible));
        CHECK(real.Regions().size() >= 20);
        const StoryLevel* sinai = real.FindLevel("promises.sinai");
        CHECK(sinai && sinai->region == "sinai" && real.FindRegion("sinai"));
        // Unknown places sit off the map; the land around Israel has a close-up.
        CHECK(real.FindRegion("eden")->offMap && real.FindRegion("uz")->offMap);
        CHECK(!real.FindRegion("sinai")->offMap && real.FindRegion("sinai")->approximate);
        CHECK(!real.FindRegion("redsea")->offMap && real.FindRegion("redsea")->approximate);
        CHECK(real.FindArea("end-times")->allBooks && !real.FindArea("kings")->allBooks);
        // The very first level is the tutorial, and only that one.
        int tutorials = 0;
        for (const auto& area : real.Areas()) {
            for (const auto& l : area.levels) tutorials += l.tutorial ? 1 : 0;
        }
        CHECK(real.FindLevel("creation.eden")->tutorial && tutorials == 1);
        // The tutorial is predictable: Genesis 1:1, 1:16, 2:7, in that order, every time.
        const StoryLevel* eden = real.FindLevel("creation.eden");
        CHECK(eden->fixedOrder);
        for (unsigned seed : {1u, 2u, 99u}) {
            std::mt19937 rng(seed);
            StoryProgress p;
            p.UpdateUnlocks(real);
            p.StartRun(*eden, bible, false, false, rng);
            const auto& v = p.Run().verses;
            CHECK(v.size() == 3);
            if (v.size() == 3) {
                CHECK(VerseKey(bible.getVerseAtIndex(v[0])) == "genesis 1:1");
                CHECK(VerseKey(bible.getVerseAtIndex(v[1])) == "genesis 1:16");
                CHECK(VerseKey(bible.getVerseAtIndex(v[2])) == "genesis 2:7");
            }
        }
        CHECK(!real.FindRegion("egypt")->offMap);
        CHECK(real.CloseUp().size > 0);
        CHECK(real.CloseUp().Contains(*real.FindRegion("jerusalem")));
        CHECK(real.CloseUp().Contains(*real.FindRegion("galilee")));
        CHECK(!real.CloseUp().Contains(*real.FindRegion("egypt")));
        CHECK(!real.CloseUp().Contains(*real.FindRegion("eden")));  // off the map
        for (const auto& r : real.Regions()) {
            CHECK(r.offMap || (r.x >= 0 && r.x <= 100 && r.y >= 0 && r.y <= 100));
        }
        StoryMap noRegion;
        CHECK(!noRegion.LoadFromText(R"({"regions":[{"id":"r","x":1,"y":1}],"areas":[{"id":"a","levels":[
            {"id":"x","pool":"ruth"},{"id":"y","region":"nowhere","pool":"ruth"}]}]})", bible));
        CHECK(noRegion.Errors().size() == 2);
    }

    // Blanks in the real map parse, and map answers can be added as guesses.
    StoryMap map;
    CHECK(map.LoadFromText(ReadFile(dir + "/story_map.json"), bible));
    const StoryLevel* eden = map.FindLevel("creation.eden");
    CHECK(eden && eden->intro.blanks.size() == 1 && eden->between.size() == 2 && !eden->outro.blanks.empty());
    CHECK(eden && eden->StoryBefore(0) == &eden->intro && eden->StoryBefore(2) == &eden->between[1]);
    CHECK(eden && eden->StoryBefore(3) == nullptr);
    const auto answers = map.AllAnswers();
    CHECK(std::find(answers.begin(), answers.end(), "abram") != answers.end());

    // Bad blanks and "between" lists are reported when the map loads.
    StoryMap bad;
    CHECK(!bad.LoadFromText(R"({"regions":[{"id":"r","x":1,"y":1}],"areas":[{"id":"a","levels":[
        {"id":"x","region": "r", "pool":"ruth","intro":"An {{ark"},
        {"id":"y","region": "r", "pool":"ruth","between":["a","b","c"]}]}]})", bible));
    CHECK(bad.Errors().size() == 2);
}

void TestStoryDone(const BibleData& bible) {
    StoryMap map;
    CHECK(map.LoadFromText(kTestMap, bible));
    std::mt19937 rng(7);
    StoryProgress p;
    p.UpdateUnlocks(map);
    p.StartRun(*map.FindLevel("a.one"), bible, false, false, rng);
    CHECK(!p.Run().storyDone);   // the intro comes first
    p.Run().storyDone = true;
    p.RecordVerseSolved(2);
    CHECK(!p.Run().storyDone);   // then the "between" story before verse 2
    StoryProgress loaded;
    loaded.FromJson(p.ToJson(bible), bible);
    CHECK(loaded.Run().active && !loaded.Run().storyDone);
}

void TestMapErrors(const BibleData& bible) {
    StoryMap map;
    CHECK(!map.LoadFromText(R"({"regions":[{"id":"r","x":1,"y":1}],"areas":[{"id":"a","levels":[
        {"id":"x","region": "r", "pool":"notabook 1"},
        {"id":"y","region": "r", "pool":"ruth 1:1-2"},
        {"id":"y","region": "r", "pool":"ruth","minStars":"lots"}]}]})", bible));
    const auto& e = map.Errors();
    auto has = [&](const std::string& s) {
        return std::any_of(e.begin(), e.end(), [&](const std::string& m) { return m.find(s) != std::string::npos; });
    };
    CHECK(has("unknown book"));
    CHECK(has("only 2 verses"));
    CHECK(has("duplicate level id"));
    CHECK(has("can't read minStars"));
}
// Every Bible version loads, Story Mode works in each, and verses are
// matched across versions by their World English Bible reference.
void TestBibleVersions(const std::string& dir) {
    BibleData web;
    CHECK(web.loadVersion(FindBibleVersion("web")));
    const std::string map = ReadFile(dir + "/story_map.json");
    StoryProgress progress;
    {
        StoryMap webMap;
        CHECK(webMap.LoadFromText(map, web));
        std::mt19937 rng(3);
        progress.UpdateUnlocks(webMap);
        progress.StartRun(*webMap.FindLevel("creation.eden"), web, false, false, rng);
    }
    const json saved = progress.ToJson(web);

    for (const auto& version : BibleVersions()) {
        BibleData bible;
        CHECK(bible.loadVersion(version));
        CHECK(std::string(bible.version().id) == version.id);
        StoryMap storyMap;
        const bool ok = storyMap.LoadFromText(map, bible);
        for (const auto& e : storyMap.Errors()) std::printf("  %s map error: %s\n", version.id, e.c_str());
        CHECK(ok);
        // Whole Bibles (not the Septuagints, Tanakhs or partial ones) have
        // nearly every Useful, Christmas and Lent verse.
        const auto books = bible.getAllBooks();
        const bool whole = std::find(books.begin(), books.end(), "genesis") != books.end() &&
                           std::find(books.begin(), books.end(), "revelation") != books.end() &&
                           books.size() >= 66;
        if (whole) {
            CHECK(bible.getUsefulVerseIndices().size() > 1000);
            CHECK(bible.getSeasonVerseIndices(Season::Christmas).size() > 60);
            CHECK(bible.getSeasonVerseIndices(Season::Lent).size() >= 43);
        }
        // A Story attempt saved in one version carries on in another.
        StoryProgress loaded;
        loaded.FromJson(saved, bible);
        // (Not in Bibles without Genesis, like Tyndale's New Testament.)
        if (storyMap.FindLevel("creation.eden")->available) {
            CHECK(loaded.Run().active && loaded.Run().levelKey == "creation.eden");
        }
    }

    // The Douay-Rheims numbers most Psalms one lower: its Psalm 22 is the
    // World English Bible's Psalm 23, and Story pools follow that.
    BibleData dr;
    CHECK(dr.loadVersion(FindBibleVersion("dr")));
    const int shepherd = dr.findStdRef("psalms", 23, 1);
    CHECK(shepherd >= 0 && dr.getVerseAtIndex(shepherd).chapter == 22);
    CHECK(dr.getVerseAtIndex(shepherd).text.find("ruleth me") != std::string::npos);
    CHECK(dr.getBookArea("tobit") == "Small stories" && dr.getBookArea("1maccabees") == "Maccabees");
    CHECK(BibleData::BookDisplayName("2maccabees") == "2 Maccabees");
    std::vector<std::string> books = dr.getAllBooks();
    CHECK(books.size() == 73);
    CHECK(books.front() == "genesis" && books.back() == "revelation");
    CHECK(std::find(books.begin(), books.end(), "tobit") - books.begin() == 16);  // after Nehemiah
}
// Hard mode's yellow book means the same author (like the web version), book
// hints work in hard mode, and the share text gives no answer away.
void TestHardModeAndShare(const BibleData& bible) {
    Verse target;
    target.book = "galatians";
    target.chapter = 5;
    target.verse = 22;
    target.area = bible.getBookArea("galatians");

    GameState normal;
    normal.Reset(GameMode::Random, 42, false, true, target);
    CHECK(normal.bookHints);
    CHECK(normal.BookGroup("romans", bible) == "Pauls letters");

    GameState hard;
    hard.Reset(GameMode::Random, 42, true, true, target);
    CHECK(hard.bookHints);  // hints stay on in hard mode
    CHECK(hard.BookGroup("romans", bible) == "Paul");
    CHECK(hard.BookGroup("acts", bible) == "Luke" && hard.BookGroup("luke", bible) == "Luke");
    CHECK(BibleData::getBookAuthor("wisdom") == "Solomon" && BibleData::getBookAuthor("danielgreek") == "Daniel");

    // A yellow Luke means "same author": Acts is allowed, Romans isn't.
    GuessRecord luke;
    luke.bookGuess = "luke";
    luke.bookColor = GuessColor::Yellow;
    luke.digitGuesses = {"0", "0", "0", "0"};
    luke.digitColors = {GuessColor::Gray, GuessColor::Gray, GuessColor::Gray, GuessColor::Gray};
    hard.history.push_back(luke);
    CHECK(!hard.CheckHardModeViolation("romans", {"0", "1", "0", "1"}, bible).empty());
    CHECK(hard.CheckHardModeViolation("acts", {"0", "1", "0", "1"}, bible).empty());
    const auto hinted = hard.FilterBooksByClues({"luke", "acts", "romans", "john"}, bible);
    CHECK(hinted.size() == 1 && hinted[0] == "acts");

    GuessRecord win;
    win.bookGuess = "galatians";
    win.bookColor = GuessColor::Green;
    win.digitGuesses = {"0", "5", "2", "2"};
    win.digitColors = {GuessColor::Green, GuessColor::Green, GuessColor::Green, GuessColor::Green};
    hard.history.push_back(win);
    const std::string share = hard.BuildShareText("KJV");
    CHECK(share.rfind("Bibirble Random (seed 42) KJV 2/7*", 0) == 0);
    CHECK(share.find("Galatians") == std::string::npos && share.find("5:22") == std::string::npos);
    CHECK(share.find("Could you beat this score?") != std::string::npos);
    CHECK(share.find("Play: https://bibirble.app/?seed=42\n") != std::string::npos);
    CHECK(share.find("Download: https://mykzeman.itch.io/bibirble") != std::string::npos);
    hard.usefulOnly = true;
    CHECK(hard.ShareLink() == "https://bibirble.app/?seed=42&useful=1");
}

// The score: 10% off for every wrong guess, up to 9% back for finding the
// different numbers and the book early. The verse is Hosea 11:9 (1, 1, 0, 9).
void TestScore() {
    const GuessColor B = GuessColor::Green, T = GuessColor::Yellow, X = GuessColor::Gray;
    auto row = [](GuessColor book, std::vector<std::string> digits, std::vector<GuessColor> colors) {
        GuessRecord r;
        r.bookColor = book;
        r.digitGuesses = std::move(digits);
        r.digitColors = std::move(colors);
        return r;
    };
    const GuessRecord right = row(B, {"1", "1", "0", "9"}, {B, B, B, B});
    const GuessRecord miss = row(X, {"2", "3", "4", "5"}, {X, X, X, X});
    const GuessRecord close = row(B, {"2", "1", "0", "9"}, {X, B, B, B});  // every number, but not the second 1
    GameState state;
    CHECK(state.Score() == 0);  // nothing played yet
    state.history = {right};
    CHECK(state.Score() == 100);  // first-try win
    state.history = {close};
    CHECK(state.Score() == 0);  // not won, so no points
    state.history = {row(T, {"5", "1", "3", "8"}, {X, B, X, X}), right};
    CHECK(state.Score() == 93);  // the 1 and half the book, of 4 things: 90 + 9 * 1.5 / 4
    CHECK(state.BuildShareText("WEB").find("\nScore: 93%\n") != std::string::npos);
    state.history = {row(X, {"1", "1", "3", "8"}, {B, B, X, X}), right};
    CHECK(state.Score() == 92);  // 1 counts once
    state.history = {row(X, {"0", "3", "3", "8"}, {T, X, X, X}), row(X, {"2", "3", "0", "8"}, {X, X, B, X}), right};
    CHECK(state.Score() == 82);  // tan, then brown: 80 + 9 * 1.5 / 8
    state.history = {close, miss, right};
    CHECK(state.Score() == 89);  // found early
    state.history = {miss, close, right};
    CHECK(state.Score() == 85);  // found late
    // Even the closest misses score less than a win with one guess fewer.
    for (int wrong = 1; wrong < 7; ++wrong) {
        state.history.assign(wrong, close);
        state.history.push_back(right);
        const int best = state.Score();
        CHECK(best == 109 - 10 * wrong);
        state.history.assign(wrong - 1, miss);
        state.history.push_back(right);
        CHECK(state.Score() == 110 - 10 * wrong && state.Score() > best);
    }
    state.history.assign(7, close);
    CHECK(state.Score() == 0);  // out of guesses, however close
    CHECK(state.BuildShareText("WEB").find("\nScore: 0%\n") != std::string::npos);
}

// A finished game shows the whole verse, even when its words don't split
// evenly into 7 parts.
void TestFullVerse(const BibleData& bible) {
    Verse verse;
    verse.text = "one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen";
    CHECK(bible.getRevealedText(verse, -1) == verse.text);
    CHECK(bible.getRevealedText(verse, 0).rfind("one two ...", 0) == 0);
    CHECK(bible.getRevealedText(verse, 6).find("...") != std::string::npos);  // still hidden on the last guess
}

// Christmas runs from December 1 to Christmas Day (December 30 in 2026).
void TestSeasons() {
    CHECK(ChristmasLastDay(2026) == 30 && ChristmasLastDay(2027) == 25);
    CHECK(SeasonOn(2026, 12, 30) == Season::Christmas && SeasonOn(2026, 12, 31) == Season::None);
    CHECK(SeasonOn(2027, 12, 1) == Season::Christmas && SeasonOn(2027, 12, 25) == Season::Christmas);
    CHECK(SeasonOn(2027, 12, 26) == Season::None && SeasonOn(2027, 11, 30) == Season::None);
    CHECK(SeasonOn(2027, 3, 1) == Season::Lent);
}

// Lent: Easter's date, the 40 days (Sundays aren't counted), and a verse in
// the World English Bible for each day.
void TestLent(const BibleData& bible) {
    const int easters[][3] = {{2008, 3, 23}, {2024, 3, 31}, {2025, 4, 20}, {2027, 3, 28}, {2028, 4, 16}, {2038, 4, 25}};
    for (const auto& e : easters) {
        int month, day;
        EasterSunday(e[0], month, day);
        CHECK(month == e[1] && day == e[2]);
        CHECK(LentPosition(e[0], month, day) == 46);
    }
    CHECK(LentPosition(2027, 2, 9) == -1 && LentPosition(2027, 2, 10) == 0);  // Ash Wednesday
    CHECK(LentPosition(2024, 2, 14) == 0 && LentPosition(2024, 3, 1) == 16);  // across a leap day
    CHECK(LentPosition(2027, 3, 26) == 44 && LentPosition(2027, 3, 29) == -1);

    CHECK(LentDay(-1) == 0 && LentDay(4) == 0 && LentDay(39) == 0 && LentDay(46) == 0);
    int expected = 0;
    for (int p = 0; p < 46; ++p) {
        if (p % 7 != 4) CHECK(LentDay(p) == ++expected);
    }
    CHECK(expected == 40);

    CHECK(std::size(kLentVerses) == 47);
    const std::vector<int> verses = bible.getSeasonVerseIndices(Season::Lent);
    CHECK(verses.size() == 47 && std::set<int>(verses.begin(), verses.end()).size() == 47);
    for (int i : verses) CHECK(!bible.getVerseAtIndex(i).mature);

    GameState game;
    game.Reset(GameMode::Random, 42, false, false, bible.getVerseAtIndex(verses[0]), Season::Lent);
    CHECK(game.ShareLink() == "https://bibirble.app/?seed=42&lent=1");
}

// The Michael Event: its days in New Zealand time, any verse, and word clues.
void TestMichael(const BibleData& bible) {
    int year;
    // 2027: daylight time (UTC+13) until Sunday April 4.
    CHECK(MichaelDay(1806317999, year) == 0 && year == 2027);  // March 29, 10:59:59 UTC
    CHECK(MichaelDay(1806318000, year) == 1);                  // midnight on March 30 in New Zealand
    CHECK(MichaelDay(1806318000 + 86400, year) == 2);
    CHECK(MichaelDay(1806318000 + 4 * 86400 - 1, year) == 4);
    CHECK(MichaelDay(1806318000 + 4 * 86400, year) == 0);
    // 2029: the clocks change on Sunday April 1, so April 2 starts an hour later in UTC.
    CHECK(MichaelDay(1869476400 + 3 * 86400, year) == 3 && year == 2029);
    CHECK(MichaelDay(1869476400 + 3 * 86400 + 3600, year) == 4);
    CHECK(MichaelDay(1869476400 + 4 * 86400 + 3599, year) == 4);
    CHECK(MichaelDay(1869476400 + 4 * 86400 + 3600, year) == 0);

    std::set<int> picks;
    for (int y = 2027; y < 2077; ++y) {
        for (int d = 1; d <= 4; ++d) {
            const int i = PickMichaelVerse(bible, y, d, false);
            CHECK(i >= 0 && !bible.getVerseAtIndex(i).mature);
            picks.insert(i);
        }
    }
    CHECK(picks.size() > 147);  // spread over the whole Bible, except March 31
    CHECK(PickMichaelVerse(bible, 2027, 2, false) == bible.findStdRef("1corinthians", 13, 13));
    CHECK(PickMichaelVerse(bible, 2040, 2, true) == bible.findStdRef("1corinthians", 13, 13));

    CHECK(PlainWord("\xE2\x80\x9C" "Don\xE2\x80\x99t,") == "dont" && PlainWord("C\xC3\xA6sar") == "caesar");
    const auto words = SplitWords("Yes\xE2\x80\x94the LORD -- he is God.");
    CHECK(words.size() == 6 && PlainWord(words[1]) == "the" && PlainWord(words[5]) == "god");
    // Punctuation stays with its word; curly quotes and long dashes count as plain ones.
    CHECK(FullWord(words[0]) == "yes-" && FullWord(words[2]) == "lord-" && FullWord(words[5]) == "god.");
    CHECK(FullWord("\xE2\x80\x9C" "Don\xE2\x80\x99t,\xE2\x80\x9D") == "\"don't,\"" && FullWord("[is]") == "is");
    const auto quoted = SplitWords("saying, \xE2\x80\x9C \xE2\x80\x98" "Come.\xE2\x80\x99 \xE2\x80\x9D");
    CHECK(quoted.size() == 2 && FullWord(quoted[1]) == "\"'come.'\"");
    const GuessColor B = GuessColor::Green, T = GuessColor::Yellow, X = GuessColor::Gray;
    CHECK((ScoreWords({"JESUS", "", "wept"}, {"Jesus", "wept."}) == std::vector<GuessColor>{B, X}));
    CHECK((ScoreWords({"the", "the", "god"}, {"The", "God", "of"}) == std::vector<GuessColor>{B, X, T}));

    CHECK((ScoreWords({"jesus", "wept"}, {"Jesus", "wept."}) == std::vector<GuessColor>{B, T}));

    MichaelGame game;
    game.answer = {"God", "is", "love."};
    game.date = "2027-03-30";
    game.versionShort = "WEB";
    game.guesses = {{"love", "is", ""}};
    CHECK(!game.Over() && game.Score() == 0);
    game.guesses.push_back({"god", "is", "love."});
    CHECK(game.Won() && game.Over() && game.Score() == 95);
    CHECK(game.ShareText().rfind("Bibirble Michael Event 2027-03-30 WEB 2/7\n\n", 0) == 0);
    CHECK(game.ShareText().find("love") == std::string::npos);
    game.guesses.assign(MichaelGame::kTries, {"god", "is", "love"});
    CHECK(!game.Won() && game.Over() && game.Score() == 0);  // out of tries
}
}  // namespace

int main() {
    const std::string dir = BIBIRBLE_SOURCE_DIR;
    BibleData bible;
    if (!bible.loadVersion(FindBibleVersion("web"))) {
        std::printf("couldn't load the World English Bible (bibles/web.json.gz)\n");
        return 1;
    }
    TestFormulas();
    TestRealMap(bible, dir);
    TestUnlocksAndStars(bible);
    TestMapErrors(bible);
    TestWordPuzzles(bible, dir);
    TestStoryDone(bible);
    TestBibleVersions(dir);
    TestHardModeAndShare(bible);
    TestScore();
    TestFullVerse(bible);
    TestSeasons();
    TestLent(bible);
    TestMichael(bible);
    std::printf("%d checks, %d failed\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
