CHANGES for recent integration work

Summary:
- Implemented a startup `LoadingDialog` check and integrated it into `main.cpp`.
- Added a small flag and accessor to `LoadingDialog` to indicate whether the data file was found.

Files changed:
- src/loading_dialog.h
  - Added `bool FoundFile() const` and `m_foundFile` flag.
  - When the JSON file is not located, the dialog sets `m_foundFile = false`.

- src/main.cpp
  - Now shows `LoadingDialog` before creating `BibirbleWindow`.
  - Displays a warning if `bible_sections.json` is missing/unreadable.

Why:
- The project had a `loading_dialog` with logic implemented in the header, but `main.cpp` did not use it. The app could start silently with missing data; adding the dialog gives a clear user-facing check.

Build fix:
- `CMakeLists.txt` now attempts to use the `WXWIN` environment variable or a common `C:/wxWidgets` install path before calling `find_package`. The `find_package` call was also changed to explicitly request `COMPONENTS core base` to improve detection on Windows.

This helps CMake discover locally installed wxWidgets on many Windows setups. If CMake still fails, follow the troubleshooting steps below to point CMake at your wxWidgets installation.

Notes / Next steps:
- `loading_dialog` currently parses `bible_sections.json` only to extract random verse text for animation; it does not hand the full dataset to `BibleData`. `BibirbleWindow` still calls `m_data.loadData("bible_sections.json")` in its constructor.
- If you want the loader to populate `BibleData` directly (e.g., to avoid double-parsing), I can refactor `LoadingDialog` to return the parsed JSON or a path and pass data into `BibleData` before creating `BibirbleWindow`.

Testing guidance:
1. Ensure `bible_sections.json` is located in the same directory as the executable (or one of the tested candidate paths).
2. Build and run the app; the loading dialog should animate and then the main window appears.
3. If the JSON cannot be found, a warning dialog will appear and the main window will start with an empty dataset (the UI will show an error message in the reveal panel).

If CMake still cannot find wxWidgets:

- Check the `WXWIN` environment variable in PowerShell:
```powershell
echo $Env:WXWIN
```
- If it's empty, set it for the session (replace path with your wxWidgets root):
```powershell
$Env:WXWIN = 'C:\path\to\wxWidgets'
```
- Then re-run CMake from a fresh `build` folder, for example:
```powershell
mkdir build
cd build
cmake -G "Visual Studio 17 2022" -A x64 ..
```
- If you installed wxWidgets via `vcpkg`, run CMake with the vcpkg toolchain file:
```powershell
cmake -DCMAKE_TOOLCHAIN_FILE=C:/path/to/vcpkg/scripts/buildsystems/vcpkg.cmake ..
```

If you'd like, I can try to detect your installed wxWidgets path in the repo environment or further adapt `CMakeLists.txt` to accept additional hints.

Build script update:
- Updated `build.ps1` to automatically use the vcpkg toolchain file. It defaults to `C:\vcpkg` but accepts a `-VcpkgPath` parameter if your vcpkg is elsewhere. The script now:
  - Ensures a `build` directory exists.
  - Removes `CMakeCache.txt` and `CMakeFiles` from the build directory to avoid stale cache issues.
  - Calls CMake with `-DCMAKE_TOOLCHAIN_FILE` pointing at vcpkg and the Visual Studio 18 2026 generator by default.

Usage example (PowerShell):
```powershell
.\build.ps1 -BuildType Release -VcpkgPath 'C:\vcpkg' -Generator 'Visual Studio 18 2026' -Arch x64
```

Contact me if you want the loader to fully populate `BibleData` to avoid redundant parsing and improve startup performance.

Recent fixes (loader and virtual keyboard):

- Loader search paths extended and animation slowed: `loading_dialog.h` now tries additional relative locations such as `Debug/` and `build/` and uses longer delays so the progress gauge is visible during startup.
- Exposed digit controls in `GameRow` via `GetDigitCtrls()` to allow the main window to bind focus events.
- Virtual keyboard now routes input into the last-focused digit control and restores focus after button presses. Implemented in `BibirbleWindow.cpp` (`HandleKeyPress` and focus bindings).

Files modified for these fixes:
- `src/loading_dialog.h`
- `src/GameRow.h`
- `src/GameRow.cpp`
- `src/BibirbleWindow.cpp`

Next step: run a build and smoke-test the UI to confirm focus and loader behavior.

---

Feature parity pass with Bibirble-web (Daily/Random modes, Hard Mode, Settings, persistence, share grid):

Summary:
- Removed the dead `menu_wireframe.h/cpp` stub (never wired into the app) and built real Start/Settings
  screens in its place.
- Ported the web version's daily-hash/seeded-RNG algorithm bit-for-bit (`src/SeededRandom.h/cpp`), verified
  against the actual JS via node for a range of inputs including today's date.
- Fixed three real bugs while porting rather than replicating them:
  - Nehemiah was miscategorized under "Prophets Minor" instead of "Historical" in both
    `BibleData::getBookArea()` and `tools/sort.py`'s AREAS dict; regenerated `bible_sections.json` so the
    shipped data's area field agrees (confirmed the diff is scoped to exactly the 330 Nehemiah entries).
  - `getRevealedText()` used to re-find each chunk's words by value via `std::find`, so a repeated word in a
    verse would only ever reveal its first occurrence. Reworked `sliceList` into `sliceIndices`, which tracks
    contiguous index ranges directly instead of searching by value.
  - The loading screen could hang forever: `wx_callafter_compat.h` (used because this wxWidgets 3.2 packaging
    has no standalone `<wx/callafter.h>`) queued its callback onto `wxTheApp`, whose pending-event queue is
    only drained by the *main* event loop -- which never starts while `LoadingDialog` is blocked inside
    `ShowModal()` from `OnInit()`. Switched to the real `wxEvtHandler::CallAfter()` member function (queues on
    the dialog itself, which the nested modal loop does drain); `wx_callafter_compat.h` is now deleted as
    unused.
- Introduced `GameState` (mode, seed, Hard Mode, stage, game-over, target verse, guess history) as the single
  source of truth, replacing `BibirbleWindow`'s scattered `m_targetVerse`/`m_currentStage`/`m_gameOver`
  members, and a single canonical `GuessColor` enum shared by `GameRow` and `GameState`.
- Added Hard Mode (`GameState::CheckHardModeViolation`): guesses must respect the previously confirmed
  book/area and revealed digits, and must reference a verse that exists in the dataset.
- Added `PersistenceManager`: a small JSON file under `wxStandardPaths`' per-user data dir remembers the
  daily lockout date and last-used seed, standing in for the web version's `localStorage`.
- Added `StartScreen` (Daily/Random/Settings, an info card, and a live countdown to the next Daily) and
  `SettingsScreen` (Hard Mode toggle, seed entry/randomize/readout), swapped in as `wxPanel`s within the
  existing `BibirbleWindow` frame. Games are now replayable (`GameRow::Reset()`), and post-game controls
  (Main Menu / Play Random / View-Set-Seed) are wired inline.
- Reworked Share to build a real Wordle-style emoji grid (`GameState::BuildShareText()`) from guess history,
  instead of a fixed templated sentence.

Files added:
- `src/SeededRandom.h/cpp`, `src/GameState.h/cpp`, `src/GuessColor.h`, `src/PersistenceManager.h/cpp`,
  `src/StartScreen.h/cpp`, `src/SettingsScreen.h/cpp`

Files removed:
- `src/menu_wireframe.h/cpp`, `src/wx_callafter_compat.h`

Testing guidance:
1. Build cleanly via `./build.sh` (or the CMake commands in the README).
2. Start screen shows Start Daily / Start Random / Settings, the info card, and a ticking countdown.
3. Settings: toggle Hard Mode, enter/randomize a seed, Back returns to the correct screen.
4. Start a Daily game, then relaunch and confirm the "already played today" lockout; a Random game with a
   blank seed generates one, persists it, and prefills Settings on next launch.
5. Deliberately violate a Hard Mode constraint and confirm the guess is rejected without being consumed.
6. Finish a game, Share, and confirm the clipboard has the correct emoji grid (only played rows) + citation.
7. Guess "Nehemiah" against a different Historical-area target verse and confirm yellow, not gray.

## Story Mode

A new mode on the start screen: a journey through the Bible in levels of 3 random verses each, with
up to 7 stars per level, star-gated unlocks, hidden prophecy bonus levels and a hidden End Times
area. Design: `docs/STORY_MODE.md`; map: `story_map.json`.

- New: `StoryMap` (loads/validates the map), `StoryProgress` (stars, unlocks, retries, save data),
  `StoryMapScreen` (the map UI), `tests/story_tests.cpp` (logic tests, `story_tests` target).
- `BibirbleWindow`: Story bar, 3-verse level loop, fail -> retry prompt, results box.
- `story_map.json` is embedded (Linux `.incbin`, Windows `STORY_MAP_JSON`); a copy on disk wins.
- `PersistenceManager` saves Story progress under `story`; `GameRow::SetGuess` restores a
  half-played verse.
- Fix found while testing: a `wxString::Format` string containing a raw non-ASCII character
  crashed in the C locale, so non-ASCII text is now joined in with `wxString::FromUTF8`.

## Story puzzles (fill in the blank)

Story text can now hold Wordle-style fill-in-the-blank puzzles: `{{answer|hint}}` in a level's
`intro`, `between` (after verses 1 and 2) or `outro`. Unlimited guesses of real English words (or any
answer in the map), green/yellow/gray letters, a hint after 6 misses, and they must be solved to
continue. See `docs/STORY_MODE.md` §3.5.

- New: `src/WordPuzzle.*` (parsing, colouring, word list), `src/StoryPuzzleDialog.*` (the story
  card), `data/words.txt` (the public-domain ENABLE English word list, embedded).
- `StoryRun::storyDone` remembers an unfinished story, so it comes back on Continue.
- `tools/check_story_map.py` checks blanks.
- Fix: verses with curly quotes or other non-ASCII text showed "(null)" in the verse panel at the end
  of a game (every mode). `UpdateRevealText()` now converts with `wxString::FromUTF8`.

## Story pages are full screens; public-domain word list

- Story text and its puzzles now show on a full screen (`src/StoryScreen.*`, swapped in like the
  map) instead of a pop-up. A passed level's results and its outro story share one screen.
- The puzzle word list is now ENABLE (172,823 words, public domain) instead of SCOWL, so no license
  notice has to ship with it.
- Story puzzles have an on-screen QWERTY keyboard (Enter, Del) whose keys turn green/yellow/gray like
  Wordle's.

## Landscape, key colours, credits

- **Landscape mode:** when the window is wider than tall, the number keys sit in a column to the right
  of the verse and guess rows (`BibirbleWindow::ApplyGameOrientation`, checked when a game starts and on
  every resize). On screens too short for the 850px portrait window (most laptops) the app opens
  in landscape (about 1000x680). The window can now be resized down to 420x420.
- **Number keys change colour** like the letter keyboard: each digit shows its best clue so far
  (`UpdateDigitKeyColours`, using `Theme::ClueColour`, the guess rows' colours).
- **No key outlines:** both keyboards use flat `wxBORDER_NONE` keys on the page background.
- **Hard Mode story puzzles** follow Wordle's hard mode (`WordHardModeViolation`).
- The "World English Bible Version" tagline moved from the top of the window to a new **Credits**
  section in Settings (Bible text, word list, icon/original game, Wordle, wxWidgets, nlohmann/json).
  Settings now scrolls.

## Bible versions

Settings has a Bible version picker: World English Bible (default), King James Version, Douay-Rheims
1899 American Edition and Catholic Public Domain Version.

- Data: each version is split into one file per book under `tools/bibles/<version>/` (the WEB files moved
  there from `tools/`). `tools/split_bible.py` does the splitting; `tools/sort.py` now builds
  `bible_sections*.json` for every version (one verse per line, about 7 MB each instead of 9 MB; the WEB
  verses are unchanged, so the Daily is too) and copies them to Bibirble-web.
- Douay-Rheims comes from yoarikso/douayrheimsbible. The first DR file tried skipped 46 chapters and
  numbered the rest straight on (its "Ruth 2" was Ruth 4), so it was replaced. This one lacks only
  Malachi 4 and Esther 11-16.
- The Douay-Rheims and CPDV number most Psalms like the Vulgate (Psalm 22 = Psalm 23). sort.py gives
  each such verse a `"ref"` (its World English Bible place), lining psalms up by their wording. Useful
  verses, Christmas verses, Story pools and Story save keys use it, so they work in every version and
  Story progress carries over between versions.
- The deuterocanonical books (Tobit, Judith, Wisdom, Sirach, Baruch, 1-2 Maccabees) are in the book
  order, names and areas.
- Story Mode: a version missing a passage (DR's Malachi 4) skips it; `check_story_map.py` checks every
  version.
- All four versions are embedded (`Bibirble.rc`, `BIBIRBLE_BLOBS` in CMakeLists.txt).
- Share text names the version; Credits name every translation and data source.
- Fix: `calculateSliceSteps` rounded down where data.js rounds up (no visible change with 7 rows).

## 32 Bible versions, Prophet Alternatives and Maccabees areas, web-style hard mode and sharing

- main's `translations/` (31 ebible.org translations) was replaced: 21 of them had saved every book's
  chapter N to the same file, so only the last book survived. `tools/fetch_ebible.py` re-downloads them
  complete and splits them into `tools/bibles/<id>/<book>.json`; KJV and Douay-Rheims now come from there too
  (the ebible DRA is complete). `tools/bible_versions.json` lists all 32 versions (31 ebible minus the WEB
  duplicate, plus the CPDV); Psalm 151 is skipped.
- `sort.py` writes gzipped `bibles/<id>.json.gz` (42 MB for all 32, instead of ~230 MB of JSON), detects
  Vulgate/Septuagint psalm numbering by itself, and generates the version lists for both games. The WEB
  verses are unchanged (same Daily).
- C++ reads the gzipped files with zlib; CMake embeds every `bibles/*.json.gz` (Windows: `bibles/bibles.rc`).
- New books and areas: Wisdom, Sirach, Prayer of Manasseh and Psalms of Solomon join Poetry; Tobit, Judith and
  Greek Esther join Small Stories; 1 Esdras joins History; new **Prophet Alternatives** (Baruch, Letter of
  Jeremiah, Greek Daniel, Song of the Three, Susanna, Bel, 2 Esdras) and **Maccabees** (1-4) areas.
- Story Mode in partial Bibles: a level without 3 verses in that version shows "Not in this Bible".
- Like the web version: hard mode's yellow book means the same author (`BibleData::getBookAuthor`), book
  hints work in hard mode, and the share text is spoiler-free ("Bibirble Daily 2026-11-23 KJV 4/7*" + grid).

## Story Mode map picture

- Story Mode opens on a map of the Bible lands (`data/story_map.png`, embedded). `story_map.json` gains
  `regions` (24 places, from Rome to Persia) and a `region` for every level, set to where its story happens.
- `StoryWorldMap` draws the picture scaled to the window (at most ~60% of its height) with a pin per region
  (orange: playable, gold: all passed, grey: locked; the number of levels inside). Clicking a pin lists that
  region's levels underneath, each showing its story area; it opens on the region you're up to.
- `StoryMap` and `check_story_map.py` check every level has a known region; tests cover it.

## Story map: sharper picture, Israel close-up, places off the map, shorter book lists

- A sharper map picture (1400 x 752), with its white border made see-through; pins moved to match.
- The crowded land around Israel has a close-up (`closeUp` in story_map.json): one 🔍 pin on the whole map,
  zoomed in each place gets its own named pin; "Whole map" zooms back out.
- Places nobody can pin down (Garden of Eden, Land of Uz, Mount Sinai, the Red Sea crossing) are
  `"offMap"`: buttons under the map instead of guessed spots.
- Story levels' book dropdown lists only the books of the level's story area (5-17 books instead of 66+).
- Mount Sinai and the Red Sea crossing are back on the map at their traditional, approximate spots
  (`"approximate"`: dashed ring, "(approx.)" label); only the Garden of Eden and the Land of Uz stay off it.
- The End Times area (`"allBooks": true`) offers every book in its book list.

## Tutorial level

- Story Mode's first level ("tutorial": true) shows a step-by-step tip bar: pick a book, type the digits,
  submit, then what the player's own colours mean, how stars and passing work. "Skip tips" hides it.
- Enter submits a guess (like the web version's Enter key).
- The tutorial is predictable: always Genesis 1:1, 1:16 and 2:7, in that order (`"fixedOrder": true`).

## Brown, tan and black; Submit on the keyboard; book colour on Windows

- New clue colours, the same as the web version: brown = right (was green), tan = close (was yellow), black =
  wrong (was gray). `Theme::ClueColour()` and `Theme::ClueTextColour()` are the one place for them; the guess
  rows, number keys and Story puzzles all use them. The share grid is 🟫/🟨/⬛ (there's no tan square emoji).
- Fix: the book dropdown's colour didn't show on Windows, where a read-only `wxComboBox` is drawn by the
  system and ignores its colours. `GameRow`'s book list is now a `BookPicker` (`wxOwnerDrawnComboBox`) that
  paints its own box, so the colour fills it on every platform, with roomier list rows.
- The Submit key moved from under the rows to the number keys, under Del (Enter still submits). Once a game
  is over the digit keys hide and Submit becomes one big Share key (`SetKeyboardGameOver`), like the web.
- Text that named the old colours (tutorial tips, Story puzzle help, What's New, Game Overview, hard mode
  message) now says brown, tan and black.

## Colour guide pop-up

- `ColourGuideDialog` shows what brown, tan and black mean, each with a sample square, and an example guess
  drawn like a game row (Luke 23:06 against John 3:16), like the web version's colour guide. It adds one line
  the web keeps in its hard mode guide: in Hard Mode a tan book means the same writer.
- It pops up once, on the first game of any mode (`ShowColourGuideOnce`; PersistenceManager saves
  `seenColourGuide`). The game's "What the colours mean" button, above the rows, opens it any time.

## Brown app icon

- The app icon's book is brown (#7a4b26, the same brown as a right clue) instead of green, like the web
  version's. `icons/bibirble.svg`, `bibirble.png` and `bibirble.ico` (256 to 16 px) were made again from
  Bibirble-web's `icons/icon.svg`.
- The Credits no longer name another game.

## Version 0.5 alpha and automatic updates

- The game has a version number: v0.5 alpha. It lives only in `CMakeLists.txt` (`project(Bibirble VERSION
  0.5.0)` and `BIBIRBLE_VERSION_LABEL`), which writes `build/generated/Version.h` from `src/Version.h.in`. The
  title bar and Settings show it.
- New `.github/workflows/release.yml`: pushing a tag like `v0.5.0-alpha` builds Windows and Linux, runs the
  tests, checks the tag matches `CMakeLists.txt`, and publishes a GitHub Release with `Bibirble.exe` and
  `Bibirble-linux-x86_64`.
- On start the game asks GitHub for its releases (`src/Updater.h/cpp`, with `wxWebRequest`, so it now links
  wxWidgets' `net` library). If one is newer it offers Update now, Later or Skip this version (remembered as
  `skippedUpdate`). `src/AppVersion.h/cpp` (no wx) reads and orders the version tags; tests in
  `tests/update_tests.cpp`.
- Update now downloads the new program next to the old one, renames the running one to `Bibirble.old`, puts the
  new one in its place and restarts. The `.old` file is deleted on the next start. If it can't write there it
  opens the release page instead.
- Settings has a new Updates section: the version, a "Check for updates when Bibirble starts" box
  (`checkForUpdates`) and a Check for updates now button.

## A new version for every pull request

- New rule (`CLAUDE.md`, `AGENTS.md`): every pull request raises the version in `CMakeLists.txt`, the patch for
  fixes and the minor for new features, keeping the `alpha` label.
- `tools/version_tag.py` prints the version's tag (like `v0.5.0-alpha`).
- `.github/workflows/release.yml` now runs on pull requests (fails if the version's tag already exists) and on
  pushes to `main` (builds `Bibirble.exe` and `Bibirble-linux-x86_64`, runs the tests and publishes the release
  if that version has none yet). Nobody needs to push tags by hand; the release creates the tag.

## Version 0.5.1 alpha: releases go to itch.io too

- `.github/workflows/release.yml` has a new `itch` job. After a release is published it uploads `Bibirble.exe`
  and `Bibirble-linux-x86_64` to itch.io with butler (`remarkablegames/setup-butler@v3.0.4`), as the `windows`
  and `linux` channels, with the release's version number.
- It needs the repo secret `BUTLER_API_KEY` (an itch.io API key) and the repo variable `ITCH_GAME` (like
  `yourname/bibirble`). While either is missing the job is skipped with a note, so releases still work.
- The version is now v0.5.1 alpha (no game changes).

## Version 0.5.2 alpha: Story level list puts titles and unlocked levels first

- Each level in the Story map's list now shows its title at the top, with its story area ("Promises") under
  it instead of above it, so the level's name is the first thing you read (`StoryMapScreen::AddLevelRow`).
- A place's level list puts its unlocked levels first and the locked ones after, each group still in story
  order (`StoryMapScreen::Rebuild`), so the levels you can play aren't hidden under locked ones.
- The version is now v0.5.2 alpha.

## Version 0.6.0 alpha: the Story map fills the screen

- Story Mode's map is now the whole screen (`src/StoryWorldMap.h/cpp`, `src/StoryMapScreen.h/cpp`). The big
  "Bibirble" title and the "Story Mode" heading are gone from this screen (`BibirbleWindow::ShowOnly()`).
- It moves like an online map: drag to slide it, zoom with the mouse wheel, a pinch, a double-click or the
  + / - buttons, and slide it with the arrow pad (hold an arrow to keep going) or the arrow keys. The middle
  button shows the whole map again.
- The land around Israel shares one 🔍 pin until you zoom in; tapping it zooms in so each place has its own pin.
- The Main Menu button, the star total, the colour hint and the off-map places (Eden, Uz) sit on the map.
- Tapping a place opens its levels in a brown box over the bottom of the map. The level cards look the same
  as before (white, with stars, Play / Retry / Continue and Hard Mode). The box scrolls when a place has many
  levels, and closes with its X or a tap on the map. The "In progress" card is gone: the level's own card says
  Continue, and the map opens on that place.
- Version labels sort alphabetically, so an "alphaview" (alpha preview) would come after alpha and before a
  beta; `tests/update_tests.cpp` checks this. This release keeps the "alpha" label: `v0.6.0-alpha`.

## Version 0.6.0 alpha: share links, and seeds always pick World English Bible verses

- The share text now ends with a link so friends can play too: `Play: https://bibirble.app` for the Daily,
  or for a Random game a link that opens the same puzzle (`https://bibirble.app/?seed=42`, plus `&useful=1`
  or `&christmas=1` when those were on), and `Download: https://mykzeman.itch.io/bibirble` for the desktop
  game (`GameState::ShareLink()`, `GameState::kDownloadUrl`). The web version shares the same link
  (Bibirble-web's `answer.js`) and opens it (`game.js`).
- `tools/sort.py` now gives `"ref": null` to every verse the World English Bible game doesn't have (the
  deuterocanon and other extra verses). Seeds skip those, so a seed is always picked from the World English
  Bible's verses and then shown in the player's version. Before, a Douay-Rheims or KJV player could get a
  different verse from the same seed (about 1 in 6 seeds); now only a version that doesn't have the verse
  differs. The verse files were rebuilt; the World English Bible's is unchanged.
- Part of v0.6.0 alpha, together with the full-screen Story map above.

## Version 0.6.0 alpha: a note when your Bible doesn't have the puzzle's verse

- Daily and Random games pick their verse from the World English Bible first, then find it in the player's
  Bible (`BibirbleWindow::PickGameVerse`, run on `m_webData` and `m_data`). The World English Bible is loaded
  the first time it's needed.
- If the player's Bible doesn't have that verse, a note under the verse says so (`m_versionNotice`). A Random
  game gives them another verse from their Bible and says to pick the World English Bible in Settings to play
  the same verse as everyone else. A Daily is played in the World English Bible instead, so everyone's Daily is
  the same verse (`GameData()` is the Bible the game is played in). The web version does the same
  (Bibirble-web's `initGame()` in `data.js`).
- Catholic Bibles: the CPDV's Esther is in the Greek order, so its Esther 1:1 was a different passage from the
  World English Bible's. `tools/sort.py` now matches Esther, and Greek-layout Daniel, verse by verse on their
  words (`text_refs()`), and the Catholic additions get `"ref": null`. The WEB Catholic and the Septuagints only
  have Greek Esther and Daniel; they're now played as Esther and Daniel (`GREEK_BOOKS`), so their verses match
  too. Out of 2000 seeds, the note now shows 9 times in the Douay-Rheims, 14 in the CPDV and 2 in the WEB
  Catholic (short verses and verses split differently).


## Version 0.6.1 alpha: no more paragraph marks in the King James Version

- Some verses in the King James Version, the King James Version with Apocrypha and the Cambridge Paragraph
  Bible showed a paragraph mark (¶) at the start or near the end. It's a mark from the printed Bibles, not part
  of the verse, and it also counted as a word, so it could be the first "word" a puzzle showed.
- `tools/sort.py` now takes the marks out of every version (`clean_text()`), and the three verse files were
  rebuilt for both games. No other words changed.
- Three King James verses (such as "And God spake unto Noah, saying,") are no longer puzzles: without the mark
  they're under the 7 words a puzzle needs.
- The Cambridge Paragraph Bible's letters ended with a printed note, like "Written to the Romans from
  Corinthus", which gave the book away. Those 14 notes are gone. Its Hebrews 13:25 is now too short to be a
  puzzle.
- The two Septuagints had a ⌃ after every "you" that means more than one person (1847 verses each). It looked
  like a mistake, so it's gone too.


## Version 0.7.0 alpha: a score out of 100

- Every Daily and Random game now ends with a score out of 100: the brown squares, plus half the tan squares,
  divided by all the squares (`GameState::Score()`). It's rounded to a whole number.
- Only the rows you played count, so a first-try win is 100 and a quick win isn't marked down for its empty rows.
- The score shows in the end message, under the verse, and in the share text (`Score: 70/100`). Story Mode
  keeps its stars instead.
- The web version has the same score (Bibirble-web's `calcScore()` in `submit.js`), and `story_tests` checks
  the maths.


## Version 0.7.0 alpha: the full verse when a game ends

- When a game ended, the last few words of some verses still showed as "...". It happened when a verse's words
  didn't split evenly into 7 parts, like Luke 2:1.
- `BibirbleWindow::UpdateRevealText()` now asks for the whole verse (stage -1), like the web version.
  `story_tests` checks it.


## Version 0.7.0 alpha: the 40 days of Lent

- From Ash Wednesday to Easter Sunday the Dailies tell one story in order (`src/LentVerses.h`): ashes, the
  wilderness, turning back to God, prayer and fasting, taking up the cross, the suffering servant, Holy Week and
  the empty tomb. Lent's 40 days leave out Sundays, so each Sunday gets a verse of hope.
- Easter moves every year, so the game works it out (`EasterSunday()` and `LentPosition()` in
  `src/SeededRandom.cpp`), by the Western church calendar. The next Lent starts on February 10, 2027.
- The app turns lavender and purple (`src/Theme.h`), the menu says which day of the 40 it is, and Settings gets a
  Lent verses switch for Random games. Story Mode keeps its usual look.
- Share text gets a cross, and a Random game's link ends with `&lent=1`.
- A shared Christmas or Lent link opens the same verse at any time of year on bibirble.app. Christmas links used
  to open a different verse outside December.
- Christmas and Lent now share one `Season` setting in place of the `christmas` one. The web version has the same
  season (Bibirble-web's `scripts/season.js` and `scripts/lent.js`), and `story_tests` checks the dates and verses.


## Version 0.7.0 alpha: Lent is blood red

- Lent's look is now deep blood red instead of purple, for the blood of the Lamb (1 Peter 1:19). It's darker than
  the Christmas red, so the two seasons don't look alike (`src/Theme.h`; `.lent` in Bibirble-web's `styles.css`).
- The crosses in the title, menu banner and Settings are plain ones that take the red, since the emoji cross has a
  purple box. Share text keeps the emoji.

## Version 0.7.0 alpha: The Michael Event

- From March 30 to April 2, New Zealand time (the same moment for everyone), the menu has a second game: Bibirble in reverse. You're given the reference and write out the verse in 7 tries, one box per word (`src/MichaelEvent.h/cpp`, `src/MichaelScreen.h/cpp`).
- Every word gets a colour: brown is the right word in the right place, tan is in the verse somewhere else, black isn't in it. Brown words stay filled in. Capitals and punctuation don't matter.
- A new verse each day, and it can be any verse in the Bible, long or short. Mature verses only come up in R18 mode, like the other games.
- It has its own keyboard, the Bible keyboard. The letters were placed by a search over every letter pair in the World English Bible for the least thumb travel (about 35% less than QWERTY), so it's the same for both games.
- It joins in with Lent: the app wears Lent's red for all four days, even in a year when Easter has already been (`Theme::LookNow()`).
- Leaving doesn't lose your guesses, and the end shows the verse, your score out of 100 and a spoiler-free Share button. The Daily is untouched, so you can play both.
- The score sum moved to `ScoreOutOf100()` in `src/GuessColor.h`, so both games share it.

## Version 0.7.0 alpha: Punctuation in the Michael Event

- Punctuation counts now. A word is only brown with its punctuation right; the right word with the wrong punctuation is tan, and stays in its box ready to be fixed. Capitals still don't matter.
- The Bible keyboard has a punctuation row, with the commonest marks under the thumbs, and brackets beside Next word.
- Curly and straight quotes are the same, and so are long and short dashes (`FullWord()` in `src/MichaelEvent.cpp`). Editors' square brackets in a few versions don't have to be typed.

## Version 0.7.1 alpha: Christmas ends on Christmas Day

- Christmas season (the Christmas verses, the menu banner and the festive colours) used to run all through December. Now it runs from December 1 to Christmas Day, December 25 (`SeasonOn()` and `ChristmasLastDay()` in `src/SeededRandom.cpp`).
- This year, 2026, it ends on December 30 instead, so it stops after today rather than going back in time.
- The banner says "this season" in place of "this month", and the Settings and What's New text no longer say December.
- Bibirble-web has the same change (`christmasLastDay()` in `scripts/season.js`). Tests: `TestSeasons` in `tests/story_tests.cpp`.

## Version 0.7.2 alpha: No points for a loss, and love on March 31

- Running out of guesses now scores 0. Before, a lost game still got points for its brown and tan squares. This goes for the Daily, Random games and the Michael Event, in the end message, under the verse and in the share text (`ScoreOutOf100()` in `src/GuessColor.h`). A win scores the same as before.
- The Michael Event's verse on March 31 is always 1 Corinthians 13:13, from the love chapter (`PickMichaelVerse()` in `src/MichaelEvent.cpp`). The other three days still get any verse in the Bible.
- Bibirble-web has the same changes (`calcScore()` in `scripts/submit.js`, `pickMichaelVerse()` in `scripts/michael.js`). Tests: `TestScore` and `TestMichael` in `tests/story_tests.cpp`.

## Version 0.7.2 alpha: Fewer guesses, more points

- A win in 3 guesses could score only 53, because every square of every guess was averaged. Now a first-try win is 100 and every wrong guess costs 10, and the brown and tan squares in the wrong guesses win back up to 9 (`ScoreOutOf100()` in `src/GuessColor.h`). That same game now scores 83.
- A win in fewer guesses always beats one in more. A win on the last guess still gets at least 40, and running out of guesses is 0.
- It goes for the Daily, Random games and the Michael Event. Bibirble-web has the same sum (`calcScore()` in `scripts/submit.js`). Tests: `TestScore` in `tests/story_tests.cpp`.

## Version 0.7.2 alpha: The score is a percentage of the numbers you found

- The score shows as a percentage (83% instead of 83/100) in the end message, under the verse and in the share text.
- The up to 9% won back after wrong guesses now comes from the verse's different numbers and its book, instead of every square. Each number counts once, so the second 1 in Hosea 11:09 adds nothing, and tan counts half (`ScorePercent()` in `src/GuessColor.h`, which replaces `ScoreOutOf100()`).
- Finding a number early is worth more than finding it late. Every wrong guess still costs 10%, so fewer guesses always scores more.
- The Michael Event counts the verse's different words the same way. Bibirble-web has the same sum (`calcScore()` in `scripts/submit.js`). Tests: `TestScore` in `tests/story_tests.cpp`.

## The game's pillars

- `docs/PILLARS.md` writes down what the game is for: get people to read the Bible, not a competition, and not just narrowing down the digits. `README.md` and `AGENTS.md` point to it, so new features get checked against it.

## Version 0.7.2 alpha: Fitting the game to its pillars

- When a Daily, Random or Michael Event game ends, "Read the whole chapter" opens the chapter the verse is from, in the same Bible version, with the verse in bold (`src/ChapterDialog.cpp`, `BibleData::getChapter()`). R18 verses are left out, with a note, unless R18 mode is on.
- The reader shows every verse, also the ones too short to be puzzles, like "Jesus wept." (John 11:35). `tools/sort.py` puts those in `data/chapter_extras.json`; the puzzles and seeds are the same as before.
- The score no longer gives points for finding numbers, since the game isn't about narrowing down the digits. A first-try win is 100%, every wrong guess costs 10%, and running out of guesses is 0% (`ScorePercent()` in `src/GuessColor.h`).
- The share text says "Can you find this verse?" instead of "Could you beat this score?", since the game isn't a competition. The Michael Event's says "Can you write out this verse?".
- Bibirble-web has the same changes (`scripts/chapter.js`, `calcScore()` in `scripts/submit.js`). Tests: `TestScore` and `TestChapter` in `tests/story_tests.cpp`.

## Version 0.7.2 alpha: Any verse of the love chapter on March 31

- The Michael Event's verse on March 31 can now be any verse of 1 Corinthians 13, not just 13:13. Each year picks one, the same for everyone (`PickMichaelVerse()` in `src/MichaelEvent.cpp`, `pickMichaelVerse()` in Bibirble-web's `scripts/michael.js`). Tests: `TestMichael` in `tests/story_tests.cpp`.

## Version 0.7.2 alpha: A secret clue to the Michael Event

- "New in this update" no longer says what the Michael Event is. It gives a clue that you solve by reading the Bible: March 30, Revelation 12:7 (Michael), then Habakkuk 2:2 (write). Bibirble-web's What's New has the same clue.
- The menu still shows the event openly once it starts.
