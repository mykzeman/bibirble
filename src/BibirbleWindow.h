#pragma once

#include <wx/wx.h>
#include "BibleData.h"
#include "GameRow.h"
#include "GameState.h"
#include "MichaelEvent.h"
#include "MichaelScreen.h"
#include "PersistenceManager.h"
#include "SettingsScreen.h"
#include "StartScreen.h"
#include "StoryMap.h"
#include "StoryMapScreen.h"
#include "StoryProgress.h"
#include "StoryScreen.h"
#include "Updater.h"
#include "WrappingText.h"

#include <map>
#include <memory>
#include <random>

class BibirbleWindow : public wxFrame {
public:
    // preloaded: verses already loaded (by LoadingDialog) for the saved Bible
    // version; if it's empty, the window loads the version itself.
    BibirbleWindow(wxWindow* parent, BibleData preloaded = BibleData());

private:
    void SetupUi();
    void SetupGamePanel(wxBoxSizer* mainLayout);
    void SetupKeyboard(wxBoxSizer* parentLayout);
    void SetupPostGameControls(wxBoxSizer* mainLayout);

    void ShowStartScreen();
    void ShowSettingsScreen();
    void ShowGamePanel();
    void ShowOnly(wxWindow* screen);
    // Story Mode keeps the usual look in December: switches Theme::StoryLook()
    // and recolours what's already built (title, buttons, backgrounds).
    void ApplyTheme(bool story);
    // Landscape (window wider than tall): the number keys go to the right of
    // the verse and guess rows instead of below them. Checked when a game
    // starts and whenever the window is resized.
    void ApplyGameOrientation();
    // Sizes the keyboard for the orientation: a strip under the rows, or a
    // column on the right. Once a game is over it's one short Share key.
    void SizeKeyboard();
    // Game over (not Story Mode): the digit keys and Del hide, and the
    // Submit key grows into one big Share key, like the web version.
    void SetKeyboardGameOver(bool over);
    // Colours the number keys by the best clue each digit has had this game.
    void UpdateDigitKeyColours();
    // The colour guide (ColourGuideDialog) pops up once, on the first game of
    // any mode. The game's "What the colours mean" button opens it any time.
    void ShowColourGuideOnce();

    void StartNewGame(GameMode mode, bool hardMode, const wxString& seedText);
    void ResetGameUi();
    void UpdateRevealText();
    void HandleKeyPress(const wxString& key);
    void FocusNext();
    void FocusPrev();
    int ProcessTurn();

    void OnStartDaily();
    void OnStartRandom();
    void OnOpenSettings();
    void OnSettingsBack();
    void OnRandomizeSeed();

    void OnMainMenu();
    void OnPlayRandom();
    void OnViewSetSeed();

    // The Michael Event: opens today's puzzle, or carries on with it.
    void OnOpenMichael();

    // Story Mode (docs/STORY_MODE.md)
    void OnOpenStory();
    void ShowStoryMap();
    void OnStoryPlay(const std::string& levelKey, bool hardMode);
    void ContinueStoryRun();
    void StartStoryVerse();
    // The books a Story level's book list offers: those of its story area.
    std::vector<std::string> StoryAreaBooks(const std::string& levelKey) const;
    void HandleStoryVerseEnd(bool won);
    void UpdateStoryHud();
    // The tutorial level's tip bar: shows the next step (pick a book, type
    // the digits, submit, what your colours mean...) from the game's state.
    void UpdateTutorialTip();
    void SaveStory();
    // Loads a Bible version (falling back to the World English Bible) and
    // rebuilds Story Mode's pools and progress for it.
    void LoadBibleVersion(const std::string& id);
    // Rebuilds what depends on the loaded verses (Story Mode pools/progress).
    void OnBibleDataLoaded();
    // Switches to the version picked in Settings, if it changed. Called
    // between games so a game never mixes two versions.
    void ApplyBibleVersionSetting();
    bool AllowMature() const;

    void OnVirtualKeyClicked(wxCommandEvent& event);
    void OnSubmit(wxCommandEvent& event);
    void OnShare(wxCommandEvent& event);

    BibleData m_data;
    // The World English Bible, loaded the first time a Daily/Random game is
    // played in another version: verses are picked from it (so a seed gives
    // the same verse everywhere), then found in the player's version.
    BibleData m_webData;
    // A Daily whose verse the player's version doesn't have is played in the
    // World English Bible, so everyone's Daily is the same verse.
    bool m_gameInWeb = false;
    // The Bible the current game is played in: m_data, or m_webData (above).
    const BibleData& GameData() const { return m_gameInWeb ? m_webData : m_data; }
    // Daily/Random verse picking in one Bible: fills candidates (the pool)
    // and season (None if the Bible has none of its verses), returns the
    // verse's index or -1.
    int PickGameVerse(const BibleData& data, GameMode mode, int64_t seed, Season& season,
                      std::vector<int>& candidates) const;
    // "This verse isn't in your version" note under the verse (hidden when empty).
    void SetVersionNotice(const wxString& text);
    WrappingText* m_versionNotice = nullptr;
    GameState m_state;
    PersistenceManager m_persistence;
    // Checks GitHub for a new version (on start and from Settings) and installs it.
    std::unique_ptr<Updater> m_updater;

    enum class ReturnScreen { Menu, Game };
    ReturnScreen m_settingsReturnTo = ReturnScreen::Menu;

    wxPanel* m_centralPanel;
    wxStaticText* m_title = nullptr;
    wxBoxSizer* m_mainLayout;

    StartScreen* m_startScreen;
    SettingsScreen* m_settingsScreen;
    StoryMapScreen* m_storyMapScreen;
    MichaelScreen* m_michaelScreen;
    MichaelGame m_michael;
    std::vector<Verse> m_michaelChapter;  // the chapter its verse is from, for the reader
    int m_michaelVerse = 0;
    StoryScreen* m_storyScreen;  // story text + fill-in-the-blank puzzles, full screen
    wxPanel* m_gamePanel;

    StoryMap m_storyMap;
    StoryProgress m_story;
    WordList m_words;  // valid guesses for story fill-in-the-blank puzzles
    std::mt19937 m_rng{std::random_device{}()};  // Story draws are not seeded
    wxPanel* m_storyHud = nullptr;
    wxStaticText* m_storyHudText = nullptr;
    wxPanel* m_tutorialBar = nullptr;          // tips on the tutorial level
    WrappingText* m_tutorialText = nullptr;
    bool m_tutorialSkipped = false;            // "Skip tips" for this session

    wxBoxSizer* m_gameLayout = nullptr;   // verse/rows column + keyboard; vertical or horizontal
    wxPanel* m_keyboardPanel = nullptr;
    std::map<std::string, wxButton*> m_digitKeys;  // "0".."9"
    std::vector<wxButton*> m_typingKeys;           // digit keys and Del (hidden once the game is over)
    bool m_landscape = false;
    bool m_keyboardGameOver = false;

    wxStaticText* m_revealPanel;
    wxPanel* m_postGameControls;

    wxPanel* m_rowsPanel;
    wxBoxSizer* m_rowsSizer;
    wxVector<GameRow*> m_rows;
    std::vector<std::string> m_allBooks;  // Books in the current game's pool, traditional order
    wxButton* m_submitBtn;  // the Submit key on the keyboard (Share once the game is over)

    wxWindow* m_focusedInput;

    wxDECLARE_EVENT_TABLE();
};
