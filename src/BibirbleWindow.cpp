#include "BibirbleWindow.h"
#include "AppVersion.h"
#include "ChapterDialog.h"
#include "ColourGuideDialog.h"
#include "Theme.h"
#include "SeededRandom.h"
#include "ChristmasVerses.h"
#include "LentVerses.h"
#include "EmbeddedData.h"
#include "WrappingText.h"
#include <wx/display.h>
#include <wx/wrapsizer.h>
#include <wx/iconbndl.h>
#include <wx/image.h>
#include <wx/mstream.h>
#include <wx/msgdlg.h>
#include <wx/scrolwin.h>
#include <wx/clipbrd.h>
#include <wx/display.h>
#include <wx/textdlg.h>
#include <algorithm>

namespace {
// Book keys to the tidy names the dropdowns show ("1samuel" -> "1 Samuel").
wxArrayString ToBookNames(const std::vector<std::string>& books) {
    wxArrayString out;
    for (const auto& book : books) out.Add(wxString::FromUTF8(BibleData::BookDisplayName(book)));
    return out;
}
// The app icon for the title bar/taskbar: from Bibirble.rc's "appicon" on
// Windows, or decoded from the PNG compiled into the Linux build.
wxIconBundle LoadAppIcons() {
#ifdef __WXMSW__
    return wxIconBundle("appicon", nullptr);
#else
    wxIconBundle bundle;
    std::string png;
    if (!ReadEmbeddedIconPng(png)) return bundle;
    if (!wxImage::FindHandler(wxBITMAP_TYPE_PNG)) wxImage::AddHandler(new wxPNGHandler);
    wxMemoryInputStream stream(png.data(), png.size());
    wxImage image;
    if (!image.LoadFile(stream, wxBITMAP_TYPE_PNG)) return bundle;
    for (int size : {16, 24, 32, 48, 64, 128, 256}) {
        wxIcon icon;
        icon.CopyFromBitmap(wxBitmap(image.Scale(size, size, wxIMAGE_QUALITY_HIGH)));
        bundle.AddIcon(icon);
    }
    return bundle;
#endif
}
}  // namespace

wxBEGIN_EVENT_TABLE(BibirbleWindow, wxFrame)
wxEND_EVENT_TABLE()

BibirbleWindow::BibirbleWindow(wxWindow* parent, BibleData preloaded)
    : wxFrame(parent, wxID_ANY, wxString::FromUTF8("Bibirble v" + AppVersion::Current().DisplayName()), wxDefaultPosition, wxSize(500, 850)) {
    // Start in landscape on screens too short for the tall portrait window
    // (most laptops); the game layout follows the window's shape either way.
    {
        const int d = wxDisplay::GetFromWindow(this);
        const wxRect area = wxDisplay(d == wxNOT_FOUND ? 0u : static_cast<unsigned>(d)).GetClientArea();
        if (area.height > 0 && area.height < 900) {
            SetSize(wxSize(std::min(1000, area.width - 40), std::min(680, area.height - 40)));
        }
        SetMinSize(wxSize(420, 420));
        Bind(wxEVT_SIZE, [this](wxSizeEvent& e) {
            e.Skip();
            if (m_gameLayout) ApplyGameOrientation();
        });
    }

    m_persistence.Load();
    if (preloaded.isLoaded()) {
        m_data = std::move(preloaded);
        OnBibleDataLoaded();
    } else {
        LoadBibleVersion(m_persistence.GetBibleVersion());
    }
    {
        std::string words;
        if (ReadWordListText(words)) m_words.Load(words);
        for (const auto& answer : m_storyMap.AllAnswers()) m_words.Add(answer);
    }

    const wxIconBundle icons = LoadAppIcons();
    if (!icons.IsEmpty()) SetIcons(icons);

    SetupUi();

    m_settingsScreen->SetBibleVersion(m_data.version().id);
    if (m_persistence.HasLastSeed()) {
        wxString seedStr = wxString::Format("%lld", (long long)m_persistence.GetLastSeed());
        m_settingsScreen->SetSeedText(seedStr);
        m_settingsScreen->SetCurrentSeedDisplay(seedStr);
    }

    ShowStartScreen();

    // Look for a new version once the window is up (never in the way of
    // starting: the check runs in the background and only speaks up if
    // there's something new).
    m_updater = std::make_unique<Updater>(this, m_persistence);
    m_settingsScreen->SetCheckForUpdates(m_persistence.GetCheckForUpdates());
    m_settingsScreen->SetOnCheckForUpdatesChanged([this](bool on) { m_persistence.SetCheckForUpdates(on); });
    m_settingsScreen->SetOnCheckNow([this]() { m_updater->Check(true); });
    if (m_persistence.GetCheckForUpdates()) {
        CallAfter([this]() { m_updater->Check(false); });
    }
}


void BibirbleWindow::SetupUi() {
    wxColour bgColor = Theme::Background();

    m_centralPanel = new wxPanel(this);
    m_centralPanel->SetBackgroundColour(bgColor);

    m_mainLayout = new wxBoxSizer(wxVERTICAL);

    // Header
    // December: Christmas trees around a red title. Lent: crosses around a
    // blood red one (see ApplyTheme()).
    m_title = new wxStaticText(m_centralPanel, wxID_ANY, "Bibirble");
    wxFont titleFont(24, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    m_title->SetFont(titleFont);
    m_mainLayout->Add(m_title, 0, wxALL | wxALIGN_CENTER, 10);
    ApplyTheme(false);


    // Start screen
    m_startScreen = new StartScreen(m_centralPanel);
    m_startScreen->SetOnStartDaily([this]() { OnStartDaily(); });
    m_startScreen->SetOnStartRandom([this]() { OnStartRandom(); });
    m_startScreen->SetOnOpenSettings([this]() { OnOpenSettings(); });
    m_startScreen->SetOnOpenStory([this]() { OnOpenStory(); });
    m_mainLayout->Add(m_startScreen, 1, wxEXPAND | wxALL, 5);

    // Settings screen
    m_settingsScreen = new SettingsScreen(m_centralPanel);
    m_settingsScreen->SetOnBack([this]() { OnSettingsBack(); });
    m_settingsScreen->SetOnRandomizeSeed([this]() { OnRandomizeSeed(); });
    m_mainLayout->Add(m_settingsScreen, 1, wxEXPAND | wxALL, 5);

    // The Michael Event
    m_startScreen->SetOnOpenMichael([this]() { OnOpenMichael(); });
    m_michaelScreen = new MichaelScreen(m_centralPanel);
    m_michaelScreen->SetOnReadChapter([this]() {
        ChapterDialog reader(this, m_michaelChapter, m_michaelVerse, wxString::FromUTF8(m_michael.versionShort),
                             AllowMature());
        reader.ShowModal();
    });
    m_michaelScreen->SetOnBack([this]() { ShowStartScreen(); });
    m_michaelScreen->SetOnGuess([this]() { m_persistence.SetMichael(m_michael.ToJson()); });
    m_mainLayout->Add(m_michaelScreen, 1, wxEXPAND | wxALL, 5);

    // Story Mode map
    m_storyMapScreen = new StoryMapScreen(m_centralPanel);
    m_storyMapScreen->SetOnBack([this]() { ShowStartScreen(); });
    m_storyMapScreen->SetOnPlay([this](const std::string& key, bool hard) { OnStoryPlay(key, hard); });
    m_mainLayout->Add(m_storyMapScreen, 1, wxEXPAND);  // edge to edge: the map is the whole screen

    // Story Mode story pages (with their puzzles)
    m_storyScreen = new StoryScreen(m_centralPanel);
    m_mainLayout->Add(m_storyScreen, 1, wxEXPAND | wxALL, 5);

    // Game panel (reveal text, post-game controls, rows, keyboard)
    SetupGamePanel(m_mainLayout);

    m_centralPanel->SetSizer(m_mainLayout);
}


void BibirbleWindow::SetupGamePanel(wxBoxSizer* parentLayout) {
    m_gamePanel = new wxPanel(m_centralPanel);
    m_gamePanel->SetBackgroundColour(Theme::Background());

    // gameLayout holds the verse/rows column and the number keys: stacked in
    // portrait, side by side in landscape (ApplyGameOrientation).
    m_gameLayout = new wxBoxSizer(wxVERTICAL);
    wxBoxSizer* gameLayout = new wxBoxSizer(wxVERTICAL);

    // Story Mode bar: level, verse 1-3 of 3, and a way back to the map.
    m_storyHud = new wxPanel(m_gamePanel);
    m_storyHud->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* hudLayout = new wxBoxSizer(wxHORIZONTAL);
    m_storyHudText = new wxStaticText(m_storyHud, wxID_ANY, "");
    m_storyHudText->SetFont(wxFont(12, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    hudLayout->Add(m_storyHudText, 1, wxALL | wxALIGN_CENTER_VERTICAL, 6);
    wxButton* mapBtn = new wxButton(m_storyHud, wxID_ANY, "Story Map");
    mapBtn->SetBackgroundColour(Theme::Accent());
    mapBtn->SetForegroundColour(Theme::AccentText());
    mapBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        SaveStory();  // the attempt (and this verse's guesses) can be continued later
        ShowStoryMap();
    });
    hudLayout->Add(mapBtn, 0, wxALL | wxALIGN_CENTER_VERTICAL, 4);
    m_storyHud->SetSizer(hudLayout);
    gameLayout->Add(m_storyHud, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    gameLayout->Show(m_storyHud, false);

    // Tutorial tips (the first Story level): what to do next, step by step.
    m_tutorialBar = new wxPanel(m_gamePanel);
    m_tutorialBar->SetBackgroundColour(wxColour(255, 248, 220));
    wxBoxSizer* tipLayout = new wxBoxSizer(wxHORIZONTAL);
    m_tutorialText = new WrappingText(m_tutorialBar, "");
    m_tutorialText->SetFont(wxFont(11, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL));
    tipLayout->Add(m_tutorialText, 1, wxALL | wxALIGN_CENTER_VERTICAL, 8);
    wxButton* skipTips = new wxButton(m_tutorialBar, wxID_ANY, "Skip tips");
    skipTips->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        m_tutorialSkipped = true;
        UpdateTutorialTip();
    });
    tipLayout->Add(skipTips, 0, wxALL | wxALIGN_CENTER_VERTICAL, 6);
    m_tutorialBar->SetSizer(tipLayout);
    gameLayout->Add(m_tutorialBar, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, 10);
    gameLayout->Show(m_tutorialBar, false);

    // Reveal Panel
    m_revealPanel = new WrappingText(m_gamePanel, "");
    m_revealPanel->SetBackgroundColour(*wxWHITE);
    m_revealPanel->SetMinSize(wxSize(-1, 100));
    gameLayout->Add(m_revealPanel, 0, wxALL | wxEXPAND, 10);

    // Shown when the puzzle's World English Bible verse isn't in the
    // player's version (see StartNewGame).
    m_versionNotice = new WrappingText(m_gamePanel, "");
    m_versionNotice->SetForegroundColour(wxColour(150, 120, 80));
    gameLayout->Add(m_versionNotice, 0, wxLEFT | wxRIGHT | wxBOTTOM | wxEXPAND, 10);
    gameLayout->Show(m_versionNotice, false);

    SetupPostGameControls(gameLayout);

    // Opens the colour guide again (it pops up by itself on the first game).
    wxButton* coloursBtn = new wxButton(m_gamePanel, wxID_ANY, "What the colours mean");
    coloursBtn->SetBackgroundColour(Theme::Accent());
    coloursBtn->SetForegroundColour(Theme::AccentText());
    coloursBtn->SetFont(wxFont(11, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    coloursBtn->SetMinSize(FromDIP(wxSize(200, 32)));
    coloursBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        ColourGuideDialog guide(this);
        guide.ShowModal();
    });
    gameLayout->Add(coloursBtn, 0, wxALIGN_RIGHT | wxRIGHT | wxBOTTOM, 10);

    // Scroll Area for Game Rows
    wxScrolledWindow* scrollArea = new wxScrolledWindow(m_gamePanel);
    scrollArea->SetScrollRate(0, 5);  // vertical only: rows shrink to fit the width
    scrollArea->SetBackgroundColour(Theme::Background());

    m_rowsSizer = new wxBoxSizer(wxVERTICAL);
    scrollArea->SetSizer(m_rowsSizer);

    // 7 Game Rows
    m_allBooks = m_data.getAllBooks();
    wxArrayString books = ToBookNames(m_allBooks);

    for (int i = 0; i < 7; ++i) {
        GameRow* row = new GameRow(scrollArea, books);
        m_rowsSizer->Add(row, 0, wxEXPAND | wxALL, 5);
        m_rows.push_back(row);
    }

    // Enter submits the guess, like the web version's Enter key.
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& e) {
        const int key = e.GetKeyCode();
        if ((key == WXK_RETURN || key == WXK_NUMPAD_ENTER) && m_gamePanel->IsShown() && !m_state.gameOver &&
            m_submitBtn && m_submitBtn->IsEnabled()) {
            wxCommandEvent submit(wxEVT_BUTTON, wxID_OK);
            OnSubmit(submit);
            return;
        }
        e.Skip();
    });

    // The tutorial's tip follows what the player does in the rows.
    for (auto* row : m_rows) {
        row->Bind(wxEVT_COMBOBOX, [this](wxCommandEvent& e) { e.Skip(); CallAfter([this]() { UpdateTutorialTip(); }); });
        row->Bind(wxEVT_TEXT, [this](wxCommandEvent& e) { e.Skip(); CallAfter([this]() { UpdateTutorialTip(); }); });
    }

    // Track focus on digit inputs so virtual keyboard can restore focus
    m_focusedInput = nullptr;
    for (auto* row : m_rows) {
        auto ctrls = row->GetDigitCtrls();
        for (auto* ctrl : ctrls) {
            if (!ctrl) continue;
            ctrl->Bind(wxEVT_SET_FOCUS, [this, ctrl](wxFocusEvent& ev) {
                m_focusedInput = ctrl;
                ev.Skip();
            });
        }
    }

    gameLayout->Add(scrollArea, 1, wxEXPAND);
    m_gameLayout->Add(gameLayout, 1, wxEXPAND);

    // Keyboard
    SetupKeyboard(m_gameLayout);

    m_gamePanel->SetSizer(m_gameLayout);
    parentLayout->Add(m_gamePanel, 1, wxEXPAND | wxALL, 5);
}


void BibirbleWindow::SetupPostGameControls(wxBoxSizer* parentLayout) {
    m_postGameControls = new wxPanel(m_gamePanel);
    // Wraps onto a second line in a narrow window (see StartScreen).
    wxWrapSizer* layout = new wxWrapSizer(wxHORIZONTAL, wxEXTEND_LAST_ON_EACH_LINE);

    wxButton* chapterBtn = new wxButton(m_postGameControls, wxID_ANY, "Read the whole chapter");
    wxButton* mainMenuBtn = new wxButton(m_postGameControls, wxID_ANY, "Main Menu");
    wxButton* playRandomBtn = new wxButton(m_postGameControls, wxID_ANY, "Play Random");
    wxButton* viewSeedBtn = new wxButton(m_postGameControls, wxID_ANY, "View / Set Seed");

    wxFont postGameBtnFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    for (wxButton* btn : {chapterBtn, mainMenuBtn, playRandomBtn, viewSeedBtn}) {
        btn->SetBackgroundColour(Theme::Accent());
        btn->SetForegroundColour(Theme::AccentText());
        btn->SetFont(postGameBtnFont);
    }

    chapterBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        const Verse& v = m_state.targetVerse;
        ChapterDialog reader(this, GameData().getChapter(v.book, v.chapter), v.verse,
                             wxString::FromUTF8(GameData().version().shortName), AllowMature());
        reader.ShowModal();
    });
    mainMenuBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnMainMenu(); });
    playRandomBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnPlayRandom(); });
    viewSeedBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { OnViewSetSeed(); });

    layout->Add(chapterBtn, 1, wxEXPAND | wxALL, 4);
    layout->Add(mainMenuBtn, 1, wxEXPAND | wxALL, 4);
    layout->Add(playRandomBtn, 1, wxEXPAND | wxALL, 4);
    layout->Add(viewSeedBtn, 1, wxEXPAND | wxALL, 4);

    m_postGameControls->SetSizer(layout);
    parentLayout->Add(m_postGameControls, 0, wxEXPAND | wxALL, 5);
    parentLayout->Show(m_postGameControls, false);
}


void BibirbleWindow::SetupKeyboard(wxBoxSizer* parentLayout) {
    wxPanel* kbPanel = new wxPanel(m_gamePanel);
    kbPanel->SetBackgroundColour(Theme::Background());  // keys are solid tiles with gaps, no outlines
    kbPanel->SetMinSize(wxSize(-1, 200));

    wxBoxSizer* hLayout = new wxBoxSizer(wxHORIZONTAL);

    auto createCol = [&](const wxArrayString& keys) {
        wxBoxSizer* col = new wxBoxSizer(wxVERTICAL);
        for (const auto& k : keys) {
            // No outline: flat keys on the coloured panel.
            wxButton* btn = new wxButton(kbPanel, wxID_ANY, k, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
            if (k.Length() == 1 && wxIsdigit(k[0])) m_digitKeys[std::string(k.utf8_str())] = btn;
            m_typingKeys.push_back(btn);
            btn->SetBackgroundColour(Theme::Accent());
            btn->SetForegroundColour(Theme::AccentText());
            wxFont btnFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
            btn->SetFont(btnFont);
            btn->SetMinSize(FromDIP(wxSize(40, 36)));

            btn->Bind(wxEVT_BUTTON, [this, k](wxCommandEvent&) {
                HandleKeyPress(k);
            });

            col->Add(btn, 1, wxEXPAND | wxALL, 3);
        }
        return col;
    };

    wxArrayString col1;
    col1.Add("1"); col1.Add("2"); col1.Add("3");
    hLayout->Add(createCol(col1), 1, wxEXPAND);

    wxArrayString col2;
    col2.Add("4"); col2.Add("5"); col2.Add("6");
    hLayout->Add(createCol(col2), 1, wxEXPAND);

    wxArrayString col3;
    col3.Add("7"); col3.Add("8"); col3.Add("9");
    hLayout->Add(createCol(col3), 1, wxEXPAND);

    wxArrayString col4;
    col4.Add("0"); col4.Add("Del");
    wxBoxSizer* lastCol = createCol(col4);

    // Submit key, under Del: checks the guess (Enter does too), and turns
    // into the Share key once the game is over.
    m_submitBtn = new wxButton(kbPanel, wxID_OK, "Submit", wxDefaultPosition, wxDefaultSize, wxBORDER_NONE);
    m_submitBtn->SetBackgroundColour(Theme::Accent());
    m_submitBtn->SetForegroundColour(Theme::AccentText());
    m_submitBtn->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    m_submitBtn->SetMinSize(FromDIP(wxSize(40, 36)));
    lastCol->Add(m_submitBtn, 1, wxEXPAND | wxALL, 3);
    hLayout->Add(lastCol, 1, wxEXPAND);

    kbPanel->SetSizer(hLayout);
    parentLayout->Add(kbPanel, 0, wxEXPAND);
    m_keyboardPanel = kbPanel;
}

void BibirbleWindow::ApplyGameOrientation() {
    if (!m_gameLayout || !m_keyboardPanel) return;
    const wxSize client = GetClientSize();
    const bool landscape = client.x > client.y;
    if (landscape == m_landscape && m_gameLayout->GetOrientation() == (landscape ? wxHORIZONTAL : wxVERTICAL)) {
        return;
    }
    m_landscape = landscape;
    m_gameLayout->SetOrientation(landscape ? wxHORIZONTAL : wxVERTICAL);
    SizeKeyboard();
}

void BibirbleWindow::SizeKeyboard() {
    if (!m_gameLayout || !m_keyboardPanel) return;
    // Portrait: a 200px-tall strip under the rows. Landscape: a column on the
    // right, as tall as the window. Game over: just the Share key, 64px tall
    // (centred top to bottom in landscape).
    const int height = m_keyboardGameOver ? 64 : -1;
    const wxSize size = m_landscape ? wxSize(300, height) : wxSize(-1, m_keyboardGameOver ? 64 : 200);
    m_keyboardPanel->SetMinSize(size);
    if (wxSizer* kb = m_keyboardPanel->GetSizer()) kb->SetMinSize(size);
    if (wxSizerItem* item = m_gameLayout->GetItem(m_keyboardPanel)) {
        item->SetFlag(m_landscape && m_keyboardGameOver ? int(wxALIGN_CENTER_VERTICAL) : int(wxEXPAND));
    }
    m_keyboardPanel->Layout();
    m_gamePanel->Layout();
    m_centralPanel->Layout();
}

void BibirbleWindow::SetKeyboardGameOver(bool over) {
    if (over == m_keyboardGameOver) return;
    m_keyboardGameOver = over;
    for (wxButton* key : m_typingKeys) key->Show(!over);
    SizeKeyboard();
}

void BibirbleWindow::UpdateDigitKeyColours() {
    auto rank = [](GuessColor c) { return c == GuessColor::Green ? 2 : c == GuessColor::Yellow ? 1 : 0; };
    std::map<std::string, GuessColor> best;
    for (const auto& record : m_state.history) {
        for (size_t i = 0; i < record.digitGuesses.size() && i < record.digitColors.size(); ++i) {
            auto it = best.find(record.digitGuesses[i]);
            // A key keeps its best clue: brown beats tan beats black.
            if (it == best.end() || rank(record.digitColors[i]) > rank(it->second)) {
                best[record.digitGuesses[i]] = record.digitColors[i];
            }
        }
    }
    for (auto& [digit, btn] : m_digitKeys) {
        auto it = best.find(digit);
        if (it == best.end()) {
            btn->SetBackgroundColour(Theme::Accent());
            btn->SetForegroundColour(Theme::AccentText());
        } else {
            btn->SetBackgroundColour(Theme::ClueColour(it->second));
            btn->SetForegroundColour(Theme::ClueTextColour(it->second));
        }
        btn->Refresh();
    }
}


namespace {
// Swaps one look's colours for the other's on a window and everything in it.
void RecolourTree(wxWindow* w, const wxColour& oldBg, const wxColour& newBg, const wxColour& oldAccent,
                  const wxColour& newAccent, const wxColour& oldText, const wxColour& newText) {
    bool changed = false;
    if (w->UseBgCol()) {
        const wxColour bg = w->GetBackgroundColour();
        if (bg == oldBg) { w->SetBackgroundColour(newBg); changed = true; }
        else if (bg == oldAccent) { w->SetBackgroundColour(newAccent); changed = true; }
    }
    if (w->UseForegroundColour()) {
        const wxColour fg = w->GetForegroundColour();
        if (fg == oldText) { w->SetForegroundColour(newText); changed = true; }
        else if (fg == oldAccent) { w->SetForegroundColour(newAccent); changed = true; }
    }
    if (changed) w->Refresh();
    for (wxWindow* child : w->GetChildren()) {
        if (!child->IsTopLevel()) RecolourTree(child, oldBg, newBg, oldAccent, newAccent, oldText, newText);
    }
}
}  // namespace

void BibirbleWindow::ApplyTheme(bool story) {
    const bool changing = Theme::StoryLook() != story;
    const wxColour oldBg = Theme::Background(), oldAccent = Theme::Accent(), oldText = Theme::AccentText();
    Theme::StoryLook() = story;
    if (changing && Theme::LookNow() != Season::None) {
        RecolourTree(m_centralPanel, oldBg, Theme::Background(), oldAccent, Theme::Accent(), oldText,
                     Theme::AccentText());
    }
    m_title->SetLabel(Theme::Christmas()
        ? wxString::FromUTF8("\xF0\x9F\x8E\x84 Bibirble \xF0\x9F\x8E\x84")  // 🎄 Bibirble 🎄
        : Theme::Lent()
        ? wxString::FromUTF8("\xE2\x9C\x9D\xEF\xB8\x8E Bibirble \xE2\x9C\x9D\xEF\xB8\x8E")  // plain crosses, in the title colour
        : wxString("Bibirble"));
    m_title->SetForegroundColour(Theme::Christmas() || Theme::Lent() ? Theme::Accent() : wxNullColour);
    m_title->Refresh();
}

void BibirbleWindow::ShowOnly(wxWindow* screen) {
    ApplyTheme(screen == m_storyMapScreen || screen == m_storyScreen ||
               (screen == m_gamePanel && m_state.mode == GameMode::Story));
    for (wxWindow* w : {static_cast<wxWindow*>(m_startScreen), static_cast<wxWindow*>(m_settingsScreen),
                        static_cast<wxWindow*>(m_storyMapScreen), static_cast<wxWindow*>(m_storyScreen),
                        static_cast<wxWindow*>(m_michaelScreen), static_cast<wxWindow*>(m_gamePanel)}) {
        m_mainLayout->Show(w, w == screen);
    }
    // The Story map fills the window, so no "Bibirble" title above it.
    m_mainLayout->Show(m_title, screen != m_storyMapScreen);
    if (m_storyHud->GetContainingSizer()) {
        m_storyHud->GetContainingSizer()->Show(m_storyHud, m_state.mode == GameMode::Story);
    }
    UpdateTutorialTip();  // only on the tutorial level
    if (screen == m_gamePanel) ApplyGameOrientation();
    m_gamePanel->Layout();
    m_centralPanel->Layout();
}

void BibirbleWindow::ShowStartScreen() { ShowOnly(m_startScreen); }

void BibirbleWindow::ShowSettingsScreen() { ShowOnly(m_settingsScreen); }

void BibirbleWindow::ShowGamePanel() { ShowOnly(m_gamePanel); }


void BibirbleWindow::OnStartDaily() {
    if (m_persistence.GetLastPlayedDaily() == GetTodayLocalDateString()) {
        // Show today's solved verse again (saved when the Daily was finished).
        wxString message = "You already played today! Come back tomorrow.";
        if (!m_persistence.GetLastDailyText().empty()) {
            message = wxString::FromUTF8(m_persistence.GetLastDailyText()) + "\n\n- " +
                      wxString::FromUTF8(m_persistence.GetLastDailyReference()) + "\n\n" + message;
        }
        wxMessageBox(message, "Bibirble", wxOK | wxICON_INFORMATION);
        return;
    }
    m_settingsReturnTo = ReturnScreen::Game;
    StartNewGame(GameMode::Daily, m_settingsScreen->GetHardMode(), wxString());
}

void BibirbleWindow::OnStartRandom() {
    m_settingsReturnTo = ReturnScreen::Game;
    StartNewGame(GameMode::Random, m_settingsScreen->GetHardMode(), m_settingsScreen->GetSeedText());
}

// Matches openMichael() in Bibirble-web's michael.js.
void BibirbleWindow::OnOpenMichael() {
    ApplyBibleVersionSetting();
    int year;
    const int day = MichaelDay(std::time(nullptr), year);
    if (!day || !m_data.isLoaded()) {
        wxMessageBox(day ? "Couldn't load the Bible verses." : "The Michael Event is over. See you next year!",
                     "Michael Event", wxOK | wxICON_INFORMATION);
        return;
    }
    // The verse is picked from the World English Bible, so it's the same for
    // everyone, then found in the player's version.
    const bool isWeb = m_data.version().id == std::string("web");
    if (!isWeb && !m_webData.isLoaded()) m_webData.loadVersion(BibleVersions().front());
    const BibleData& web = isWeb ? m_data : m_webData;
    const bool allowMature = m_settingsScreen->GetR18Mode();

    MichaelGame game;
    game.key = std::to_string(year) + "-" + std::to_string(day);
    Verse webVerse = web.getVerseAtIndex(PickMichaelVerse(web, year, day, allowMature));
    game.versionId = m_data.version().id;
    bool resumed = false;
    try {
        // A game carries on with the verse and Bible version it was started in.
        const nlohmann::json& saved = m_persistence.GetMichael();
        if (saved.is_object() && saved.value("key", "") == game.key) {
            const std::string ref = saved.at("ref");
            const size_t space = ref.find(' '), colon = ref.find(':');
            const int i = web.findStdRef(ref.substr(0, space), std::stoi(ref.substr(space + 1)),
                                         std::stoi(ref.substr(colon + 1)));
            auto guesses = saved.at("guesses").get<std::vector<std::vector<std::string>>>();
            const std::string version = saved.at("version");
            if (i >= 0) {
                webVerse = web.getVerseAtIndex(i);
                game.guesses = guesses;
                game.versionId = version;
                resumed = true;
            }
        }
    } catch (...) {
        // An unreadable save: start today's puzzle again.
    }
    game.ref = webVerse.book + " " + std::to_string(webVerse.stdChapter) + ":" + std::to_string(webVerse.stdVerse);

    // The Bible it's played in: normally the player's, but a saved game may
    // have been started in another.
    BibleData other;
    const BibleData* own = &m_data;
    if (game.versionId == "web") {
        own = &web;
    } else if (game.versionId != m_data.version().id) {
        other.loadVersion(FindBibleVersion(game.versionId));
        own = &other;
    }
    int index = own->findStdRef(webVerse.book, webVerse.stdChapter, webVerse.stdVerse);
    if (index >= 0 && !resumed && !allowMature && own->getVerseAtIndex(index).mature) index = -1;
    wxString notice;
    if (index < 0) {
        notice = "Today's verse is from the World English Bible instead of the " +
                 wxString::FromUTF8(own->version().name) + ".";
        own = &web;
        index = web.findStdRef(webVerse.book, webVerse.stdChapter, webVerse.stdVerse);
    }
    const Verse verse = own->getVerseAtIndex(index);
    m_michaelVerse = verse.verse;
    m_michaelChapter = own->getChapter(verse.book, verse.chapter);
    static const char* const dates[] = {"-03-30", "-03-31", "-04-01", "-04-02"};
    game.date = std::to_string(year) + dates[day - 1];
    game.versionId = own->version().id;
    game.versionShort = own->version().shortName;
    game.reference = BibleData::BookDisplayName(verse.book) + " " + std::to_string(verse.chapter) + ":" +
                     std::to_string(verse.verse);
    game.text = verse.text;
    game.answer = SplitWords(verse.text);
    m_michael = game;
    ShowOnly(m_michaelScreen);
    m_michaelScreen->Show(m_michael, wxString::Format("Michael Event, day %d of 4", day), notice);
}

void BibirbleWindow::OnOpenSettings() {
    m_settingsReturnTo = ReturnScreen::Menu;
    ShowSettingsScreen();
}

void BibirbleWindow::ApplyBibleVersionSetting() {
    const std::string version = m_settingsScreen->GetBibleVersion();
    if (version == m_data.version().id) return;
    SaveStory();  // keyed by World English Bible references, so it carries over
    LoadBibleVersion(version);
    m_persistence.SetBibleVersion(m_data.version().id);
    m_settingsScreen->SetBibleVersion(m_data.version().id);
}

void BibirbleWindow::OnSettingsBack() {
    // A new Bible version applies to the next game, never the one being
    // played (its verse and book list came from the old version).
    if (m_settingsReturnTo != ReturnScreen::Game) ApplyBibleVersionSetting();
    if (m_settingsReturnTo == ReturnScreen::Game) {
        ShowGamePanel();
    } else {
        ShowStartScreen();
    }
}

void BibirbleWindow::OnRandomizeSeed() {
    int64_t seed = GenerateRandomSeed();
    wxString seedStr = wxString::Format("%lld", (long long)seed);
    m_settingsScreen->SetSeedText(seedStr);
    m_settingsScreen->SetCurrentSeedDisplay(seedStr);
}

void BibirbleWindow::OnMainMenu() {
    ResetGameUi();
    ShowStartScreen();
}

void BibirbleWindow::OnPlayRandom() {
    m_settingsScreen->SetSeedText("");
    StartNewGame(GameMode::Random, m_settingsScreen->GetHardMode(), wxString());
}

void BibirbleWindow::OnViewSetSeed() {
    wxString current = wxString::Format("%lld", (long long)m_state.seed);
    wxTextEntryDialog dlg(this, "View or enter seed (leave blank to cancel):", "Bibirble", current);
    if (dlg.ShowModal() != wxID_OK) return;

    wxString entered = dlg.GetValue();
    if (entered.IsEmpty()) return;

    m_settingsScreen->SetSeedText(entered);
    StartNewGame(GameMode::Random, m_settingsScreen->GetHardMode(), entered);
}


void BibirbleWindow::StartNewGame(GameMode mode, bool hardMode, const wxString& seedText) {
    ApplyBibleVersionSetting();
    if (!m_data.isLoaded()) {
        m_revealPanel->SetLabel("Failed to load data. Please ensure bible_sections.json is in the directory.");
        m_submitBtn->Enable(false);
        ShowGamePanel();
        return;
    }

    int64_t seed;
    if (mode == GameMode::Daily) {
        seed = GetDailySeed();
    } else if (!seedText.IsEmpty()) {
        seed = SeedFromText(std::string(wxString(seedText).Trim().Trim(false).mb_str()));
    } else {
        seed = GenerateRandomSeed();
    }

    // The verse is picked from the World English Bible, then found in the
    // player's version, so a seed (and the Daily) is the same verse in every
    // Bible. If their version doesn't have it, a Daily is played in the World
    // English Bible; a Random game picks from their version and says so.
    // Matches initGame() in Bibirble-web's data.js.
    m_gameInWeb = false;
    wxString notice;
    Season season = Season::None;
    std::vector<int> candidates;
    int idx = -1;
    if (m_data.version().id != std::string("web")) {
        if (!m_webData.isLoaded()) m_webData.loadVersion(BibleVersions().front());
    }
    if (m_data.version().id != std::string("web") && m_webData.isLoaded()) {
        Season webSeason = Season::None;
        std::vector<int> webCandidates;
        const int webIdx = PickGameVerse(m_webData, mode, seed, webSeason, webCandidates);
        idx = PickGameVerse(m_data, mode, seed, season, candidates);
        if (webIdx != -1) {
            const Verse webVerse = m_webData.getVerseAtIndex(webIdx);
            const int local = m_data.findStdRef(webVerse.book, webVerse.stdChapter, webVerse.stdVerse);
            const wxString versionName = wxString::FromUTF8(m_data.version().name);
            if (local != -1 && std::find(candidates.begin(), candidates.end(), local) != candidates.end()) {
                idx = local;
            } else if (mode == GameMode::Daily) {
                m_gameInWeb = true;
                season = webSeason;
                candidates = webCandidates;
                idx = webIdx;
                notice = "Today's verse isn't in the " + versionName +
                         ", so this Daily is in the World English Bible, the same as everyone else's.";
            } else {
                notice = "This puzzle's verse isn't in the " + versionName +
                         ", so you got a different verse. To play the same verse as everyone else, "
                         "pick the World English Bible in Settings.";
            }
        }
    } else {
        idx = PickGameVerse(m_data, mode, seed, season, candidates);
    }
    const BibleData& data = GameData();
    // Only offer books that can be the answer in this game's verse pool.
    m_allBooks = data.getBooks(candidates);
    Verse verse = data.getVerseAtIndex(idx);
    m_state.Reset(mode, seed, hardMode, m_settingsScreen->GetBookHints(), verse, season);
    m_state.usefulOnly = season == Season::None && m_settingsScreen->GetUsefulOnly();

    if (mode == GameMode::Random) {
        wxString seedStr = wxString::Format("%lld", (long long)seed);
        m_settingsScreen->SetSeedText(seedStr);
        m_settingsScreen->SetCurrentSeedDisplay(seedStr);
        m_persistence.SetLastSeed(seed);
    } else {
        m_settingsScreen->SetCurrentSeedDisplay("none");
    }

    ResetGameUi();
    SetVersionNotice(notice);
    UpdateRevealText();
    ShowGamePanel();
    ShowColourGuideOnce();
}

int BibirbleWindow::PickGameVerse(const BibleData& data, GameMode mode, int64_t seed, Season& season,
                                  std::vector<int>& candidates) const {
    // Christmas and Lent: the Daily is always one of the season's verses;
    // Random games are too while its verses setting is on. Matches the web
    // version.
    season = mode == GameMode::Daily || m_settingsScreen->GetSeasonVerses() ? CurrentSeason() : Season::None;
    candidates.clear();
    if (season != Season::None) {
        for (int i : data.getSeasonVerseIndices(season)) {
            if (!data.getVerseAtIndex(i).mature || m_settingsScreen->GetR18Mode()) {
                candidates.push_back(i);
            }
        }
        if (candidates.empty()) season = Season::None;
    }
    if (season == Season::None) {
        candidates = data.getCandidateIndices(
            m_settingsScreen->GetUsefulOnly(), m_settingsScreen->GetR18Mode());
    }
    if (candidates.empty()) return -1;
    if (season == Season::Lent && mode == GameMode::Daily) {
        // Lent: today's verse on the walk from Ash Wednesday to Easter.
        int year, month, day;
        GetTodayLocalDate(year, month, day);
        const int position = LentPosition(year, month, day);
        if (position != -1) {
            const UsefulVerseRef& ref = kLentVerses[position];
            const int today = data.findStdRef(ref.book, ref.chapter, ref.verse);
            if (std::find(candidates.begin(), candidates.end(), today) != candidates.end()) return today;
        }
    }
    if (season == Season::Christmas && mode == GameMode::Daily) {
        int special = -1;
        for (int k = 0; k < (int)candidates.size(); ++k) {
            const Verse v = data.getVerseAtIndex(candidates[k]);
            if (v.book == kChristmasDayVerse.book && v.stdChapter == kChristmasDayVerse.chapter &&
                v.stdVerse == kChristmasDayVerse.verse) {
                special = k;
                break;
            }
        }
        int year, month, day;
        GetTodayLocalDate(year, month, day);
        return candidates[PickChristmasDailyPosition((int)candidates.size(), special, year, day)];
    }
    return data.pickByKey(seed, candidates);
}

void BibirbleWindow::SetVersionNotice(const wxString& text) {
    m_versionNotice->SetLabel(text);
    m_gamePanel->GetSizer()->Show(m_versionNotice, !text.IsEmpty());
    m_gamePanel->Layout();
}

void BibirbleWindow::ShowColourGuideOnce() {
    if (m_persistence.GetSeenColourGuide()) return;
    m_persistence.SetSeenColourGuide();
    // After the game screen has drawn, so the guide opens over it.
    CallAfter([this]() {
        ColourGuideDialog guide(this);
        guide.ShowModal();
    });
}


void BibirbleWindow::ResetGameUi() {
    wxArrayString books = ToBookNames(m_allBooks);
    for (auto* row : m_rows) {
        row->Reset();
        row->SetBooks(books);
    }
    if (!m_rows.empty()) {
        m_rows[0]->setDisabled(false);
    }

    SetKeyboardGameOver(false);
    m_submitBtn->SetLabel("Submit");
    m_submitBtn->Enable(true);
    Unbind(wxEVT_BUTTON, &BibirbleWindow::OnSubmit, this, wxID_OK);
    Unbind(wxEVT_BUTTON, &BibirbleWindow::OnShare, this, wxID_OK);
    Bind(wxEVT_BUTTON, &BibirbleWindow::OnSubmit, this, wxID_OK);

    if (m_postGameControls && m_postGameControls->GetContainingSizer()) {
        m_postGameControls->GetContainingSizer()->Show(m_postGameControls, false);
    }
    UpdateDigitKeyColours();  // history is empty for a new game or verse
    if (m_gamePanel) m_gamePanel->Layout();
}


void BibirbleWindow::UpdateRevealText() {
    // Verse text is UTF-8 (curly quotes, dashes...): convert it explicitly,
    // since passing a std::string to wxString::Format or wxString's
    // constructor uses the C locale and turns such verses into "(null)".
    wxString text;
    if (m_state.gameOver && m_state.currentStage == -1) {
        text = wxString::FromUTF8(GameData().getRevealedText(m_state.targetVerse, -1)) +
               wxString::Format("\n\n- %s %d:%d",
                               wxString::FromUTF8(BibleData::BookDisplayName(m_state.targetVerse.book)),
                               m_state.targetVerse.chapter, m_state.targetVerse.verse);
        // Story Mode has stars instead of a score.
        if (m_state.mode != GameMode::Story) {
            text += wxString::Format("\nScore: %d%%", m_state.Score());
        }
    } else {
        text = wxString::FromUTF8(GameData().getRevealedText(m_state.targetVerse, m_state.currentStage));
    }
    m_revealPanel->SetLabel(text);  // WrappingText wraps it to the panel width
}


void BibirbleWindow::HandleKeyPress(const wxString& key) {
    auto isEditableDigit = [](wxTextCtrl* ctrl) {
        return ctrl && ctrl->IsEnabled() && ctrl->IsEditable();
    };

    // Determine target text control
    wxTextCtrl* focused = dynamic_cast<wxTextCtrl*>(m_focusedInput);
    if (focused && !isEditableDigit(focused)) {
        focused = nullptr;
    }

    // If nothing focused, pick the first editable digit in the current active row
    if (!focused) {
        if (m_state.currentStage >= 0 && m_state.currentStage < (int)m_rows.size()) {
            auto ctrls = m_rows[m_state.currentStage]->GetDigitCtrls();
            for (auto* c : ctrls) {
                if (isEditableDigit(c)) { focused = c; break; }
            }
        }
    }

    // If still no control, try to find any enabled digit control
    if (!focused) {
        for (auto* row : m_rows) {
            auto ctrls = row->GetDigitCtrls();
            for (auto* c : ctrls) { if (isEditableDigit(c)) { focused = c; break; } }
            if (focused) break;
        }
    }

    if (!focused) return;

    if (key == "Del") {
        focused->Clear();
        focused->SetFocus();
        return;
    }

    // Only handle single-digit keys
    if (key.Length() == 1 && isdigit(key[0])) {
        focused->SetValue(key);
        // move focus to next digit in the same row if available
        for (auto* row : m_rows) {
            auto ctrls = row->GetDigitCtrls();
            for (size_t i = 0; i < ctrls.size(); ++i) {
                if (ctrls[i] == focused) {
                    if (i + 1 < ctrls.size() && isEditableDigit(ctrls[i + 1])) {
                        ctrls[i+1]->SetFocus();
                        m_focusedInput = ctrls[i+1];
                    } else {
                        focused->SetFocus();
                    }
                    return;
                }
            }
        }
    }
}

void BibirbleWindow::OnVirtualKeyClicked(wxCommandEvent& event) {
    // This will be overridden by button clicks
}

void BibirbleWindow::OnSubmit(wxCommandEvent& event) {
    if (m_state.gameOver) return;

    if (m_state.currentStage >= (int)m_rows.size()) return;

    GameRow* activeRow = m_rows[m_state.currentStage];
    if (!activeRow->isComplete()) {
        wxMessageBox("Please complete all fields in the current row before submitting.",
                    "Bibirble", wxOK | wxICON_WARNING);
        return;
    }

    if (m_state.hardMode) {
        std::string violation = m_state.CheckHardModeViolation(
            activeRow->getBook(), activeRow->getDigits(), GameData());
        if (!violation.empty()) {
            wxMessageBox(violation, "Bibirble", wxOK | wxICON_WARNING);
            return;
        }
    }

    int result = ProcessTurn();
    UpdateDigitKeyColours();
    if (result == -1 && m_state.mode == GameMode::Story) {
        const GuessRecord& last = m_state.history.back();
        const bool won = last.bookColor == GuessColor::Green &&
            std::all_of(last.digitColors.begin(), last.digitColors.end(),
                        [](GuessColor c) { return c == GuessColor::Green; });
        m_state.gameOver = true;
        m_state.currentStage = -1;
        UpdateRevealText();
        HandleStoryVerseEnd(won);
        return;
    }
    if (result == -1) {
        m_state.gameOver = true;
        m_state.currentStage = -1;
        UpdateRevealText();
        m_submitBtn->SetLabel("Share");
        SetKeyboardGameOver(true);
        Unbind(wxEVT_BUTTON, &BibirbleWindow::OnSubmit, this, wxID_OK);
        Bind(wxEVT_BUTTON, &BibirbleWindow::OnShare, this, wxID_OK);

        if (m_state.mode == GameMode::Daily) {
            const Verse& v = m_state.targetVerse;
            m_persistence.SetLastDailyAnswer(v.text,
                BibleData::BookDisplayName(v.book) + " " + std::to_string(v.chapter) + ":" +
                std::to_string(v.verse) + " (" + GameData().version().shortName + ")");
            m_persistence.SetLastPlayedDaily(GetTodayLocalDateString());
        }

        if (m_postGameControls && m_postGameControls->GetContainingSizer()) {
            m_postGameControls->GetContainingSizer()->Show(m_postGameControls, true);
        }
        m_gamePanel->Layout();
    } else {
        m_state.currentStage = result;
        if (m_state.bookHints) {
            wxArrayString hinted = ToBookNames(m_state.FilterBooksByClues(m_allBooks, GameData()));
            for (int i = result; i < (int)m_rows.size(); ++i) {
                m_rows[i]->SetBooks(hinted);
            }
        }
        UpdateRevealText();
        if (m_state.mode == GameMode::Story) {
            // Save every guess so a closed or abandoned verse resumes as it was.
            m_story.Run().currentGuesses = m_state.history;
            SaveStory();
        }
        UpdateTutorialTip();
    }
}


int BibirbleWindow::ProcessTurn() {
    GameRow* activeRow = m_rows[m_state.currentStage];

    std::string bookGuess = activeRow->getBook();
    std::vector<std::string> inputs = activeRow->getDigits();

    int correctCount = 0;

    // Check Book
    GuessColor bookColor;
    if (bookGuess == m_state.targetVerse.book) {
        bookColor = GuessColor::Green;
        correctCount++;
    } else if (m_state.BookGroup(bookGuess, GameData()) == m_state.BookGroup(m_state.targetVerse.book, GameData())) {
        bookColor = GuessColor::Yellow;
    } else {
        bookColor = GuessColor::Gray;
    }
    activeRow->setBookColor(bookColor);

    // Check Digits
    char chStr[3], vStr[3];
    snprintf(chStr, sizeof(chStr), "%02d", m_state.targetVerse.chapter);
    snprintf(vStr, sizeof(vStr), "%02d", m_state.targetVerse.verse);
    std::vector<std::string> answerDigits = {
        std::string(1, chStr[0]), std::string(1, chStr[1]),
        std::string(1, vStr[0]), std::string(1, vStr[1])
    };

    std::vector<GuessColor> results(4, GuessColor::Gray);
    std::vector<std::string> answerPool = answerDigits;

    // Pass 1: Green
    for (int i = 0; i < 4; ++i) {
        if (inputs[i] == answerPool[i]) {
            results[i] = GuessColor::Green;
            answerPool[i] = "";
            correctCount++;
        }
    }

    // Pass 2: Yellow
    for (int i = 0; i < 4; ++i) {
        if (results[i] != GuessColor::Green) {
            for (int j = 0; j < 4; ++j) {
                if (inputs[i] == answerPool[j] && !answerPool[j].empty()) {
                    results[i] = GuessColor::Yellow;
                    answerPool[j] = "";
                    break;
                }
            }
        }
    }

    activeRow->setDigitColors(results);
    activeRow->lockSubmitted();

    GuessRecord record;
    record.bookGuess = bookGuess;
    record.bookColor = bookColor;
    record.digitGuesses = inputs;
    record.digitColors = results;
    m_state.history.push_back(record);

    // Story Mode shows its own messages (HandleStoryVerseEnd).
    const bool story = m_state.mode == GameMode::Story;
    if (correctCount == 5) {
        if (!story) {
            wxMessageBox(wxString::Format("You got it correct! Your score: %d%%", m_state.Score()),
                         "Winner", wxOK | wxICON_INFORMATION);
        }
        return -1;
    } else if (story && m_state.currentStage + 1 >= (int)m_rows.size()) {
        return -1;
    } else if (m_state.currentStage + 1 >= (int)m_rows.size()) {
        wxString msg = wxString::Format(
            "You ran out of guesses. The correct answer was %s %d:%d. "
            "Maybe you should read your Bible to reflect on what you got wrong!\n\nYour score: %d%%",
            wxString::FromUTF8(BibleData::BookDisplayName(m_state.targetVerse.book)),
            m_state.targetVerse.chapter, m_state.targetVerse.verse, m_state.Score());
        wxMessageBox(msg, "Game Over", wxOK | wxICON_INFORMATION);
        return -1;
    }

    // Enable next only after this row is locked with visible colors.
    if (m_state.currentStage + 1 < (int)m_rows.size()) {
        m_rows[m_state.currentStage + 1]->setDisabled(false);
    }

    return m_state.currentStage + 1;
}


void BibirbleWindow::FocusNext() {
    // For future implementation
}

void BibirbleWindow::FocusPrev() {
    // For future implementation
}

void BibirbleWindow::OnShare(wxCommandEvent& event) {
    wxString shareText = wxString::FromUTF8(m_state.BuildShareText(GameData().version().shortName).c_str());

    if (wxTheClipboard->Open()) {
        wxTheClipboard->SetData(new wxTextDataObject(shareText));
        wxTheClipboard->Close();
    }

    m_submitBtn->SetLabel("Copied to Clipboard");
}


// ---------------------------------------------------------------- Story Mode

void BibirbleWindow::LoadBibleVersion(const std::string& id) {
    const BibleVersion& wanted = FindBibleVersion(id);
    if (!m_data.loadVersion(wanted) && &wanted != &BibleVersions().front()) {
        m_data.loadVersion(BibleVersions().front());  // fall back to the World English Bible
    }
    OnBibleDataLoaded();
}

void BibirbleWindow::OnBibleDataLoaded() {
    if (!m_data.isLoaded()) return;
    // Story pools are resolved against the loaded verses, so they're rebuilt
    // for each version; progress is keyed by World English Bible references.
    m_storyMap.Load(m_data);
    m_story.FromJson(m_persistence.GetStory(), m_data);
    if (m_storyMap.IsLoaded()) {
        // Drop a saved attempt whose level no longer exists in the map.
        if (m_story.Run().active && !m_storyMap.FindLevel(m_story.Run().levelKey)) m_story.ClearRun();
        m_story.UpdateUnlocks(m_storyMap);
    }
}

bool BibirbleWindow::AllowMature() const {
    return m_settingsScreen->GetR18Mode();
}

void BibirbleWindow::SaveStory() {
    if (m_data.isLoaded()) m_persistence.SetStory(m_story.ToJson(m_data));
}

void BibirbleWindow::OnOpenStory() {
    ApplyBibleVersionSetting();
    if (!m_data.isLoaded()) {
        wxMessageBox("Story Mode needs the Bible data, which didn't load.", "Bibirble", wxOK | wxICON_WARNING);
        return;
    }
    ShowStoryMap();
}

void BibirbleWindow::ShowStoryMap() {
    if (m_storyMap.IsLoaded()) m_story.UpdateUnlocks(m_storyMap);
    m_storyMapScreen->ShowMap(m_storyMap, m_story, m_data, AllowMature());
    ShowOnly(m_storyMapScreen);
}

void BibirbleWindow::OnStoryPlay(const std::string& levelKey, bool hardMode) {
    const StoryLevel* level = m_storyMap.FindLevel(levelKey);
    if (!level || !level->available || !m_story.IsUnlocked(levelKey)) return;

    const StoryRun& run = m_story.Run();
    const bool resume = run.active && run.levelKey == levelKey;
    if (!resume) {
        // Hard Mode only once this level has 4+ stars.
        const bool hard = hardMode && level->allowHard && m_story.HardModeUnlocked(levelKey);
        const LevelProgress* lp = m_story.Get(levelKey);
        const bool retryAfterFail = lp && lp->failedVerse >= 0;
        m_story.StartRun(*level, m_data, AllowMature(), hard, m_rng);
        // The intro was already read (and its puzzles solved) on the attempt
        // that just failed.
        if (retryAfterFail) m_story.Run().storyDone = true;
        SaveStory();
    }
    ContinueStoryRun();
}

// Shows the story due before the next verse (the intro, or the "between"
// text after verse 1 or 2) as a full screen -- its blanks must be solved to
// go on -- then starts that verse. "Back to map" leaves the attempt saved
// with the story still to do.
void BibirbleWindow::ContinueStoryRun() {
    StoryRun& run = m_story.Run();
    const StoryLevel* level = m_storyMap.FindLevel(run.levelKey);
    if (!run.active || !level) return;
    const StoryText* text = run.storyDone ? nullptr : level->StoryBefore(run.solvedCount);
    if (!text || text->Empty()) {
        run.storyDone = true;
        SaveStory();
        StartStoryVerse();
        return;
    }
    m_storyScreen->ShowStory(wxString::FromUTF8(level->title), wxString(), *text, m_words, run.hardMode,
        [this]() {
            m_story.Run().storyDone = true;
            SaveStory();
            StartStoryVerse();
        },
        [this]() {
            SaveStory();
            ShowStoryMap();
        });
    ShowOnly(m_storyScreen);
}

std::vector<std::string> BibirbleWindow::StoryAreaBooks(const std::string& levelKey) const {
    const StoryLevel* level = m_storyMap.FindLevel(levelKey);
    const StoryArea* area = level ? m_storyMap.FindArea(level->areaId) : nullptr;
    if (!area || area->allBooks) return m_data.getAllBooks();
    std::vector<int> indices;
    for (const auto* list : {&area->levels, &area->bonusLevels}) {
        for (const auto& l : *list) indices.insert(indices.end(), l.pool.begin(), l.pool.end());
    }
    std::vector<std::string> books = m_data.getBooks(indices);
    return books.empty() ? m_data.getAllBooks() : books;
}

void BibirbleWindow::StartStoryVerse() {
    const StoryRun& run = m_story.Run();
    if (!run.active) return;
    const Verse verse = m_data.getVerseAtIndex(run.verses[run.solvedCount]);

    // The book list holds the books of this level's story area (every level
    // and bonus level in it), so a Kings level offers Ruth to Chronicles and
    // its prophets instead of all 66+ books. An "allBooks" area (the End
    // Times) offers every book. Not just the level's own pool:
    // that would give the answer away.
    m_allBooks = StoryAreaBooks(run.levelKey);
    m_gameInWeb = false;
    SetVersionNotice(wxString());
    m_state.Reset(GameMode::Story, 0, run.hardMode, m_settingsScreen->GetBookHints(), verse);
    m_settingsScreen->SetCurrentSeedDisplay("none");
    ResetGameUi();

    // Put back guesses already made on this verse (after closing the app or
    // going back to the map).
    const std::vector<GuessRecord> saved = run.currentGuesses;
    for (size_t i = 0; i < saved.size() && i + 1 < m_rows.size(); ++i) {
        GameRow* row = m_rows[i];
        row->setDisabled(false);
        row->SetGuess(saved[i].bookGuess, saved[i].digitGuesses);
        row->setBookColor(saved[i].bookColor);
        row->setDigitColors(saved[i].digitColors);
        row->lockSubmitted();
        m_state.history.push_back(saved[i]);
        m_state.currentStage = static_cast<int>(i) + 1;
    }
    if (m_state.currentStage > 0) {
        m_rows[m_state.currentStage]->setDisabled(false);
        if (m_state.bookHints) {
            wxArrayString hinted = ToBookNames(m_state.FilterBooksByClues(m_allBooks, GameData()));
            for (int i = m_state.currentStage; i < (int)m_rows.size(); ++i) m_rows[i]->SetBooks(hinted);
        }
    }

    UpdateDigitKeyColours();
    UpdateRevealText();
    UpdateStoryHud();
    UpdateTutorialTip();
    ShowGamePanel();
    ShowColourGuideOnce();
}

void BibirbleWindow::UpdateTutorialTip() {
    if (!m_tutorialBar) return;
    const StoryRun& run = m_story.Run();
    const StoryLevel* level = m_state.mode == GameMode::Story && run.active ? m_storyMap.FindLevel(run.levelKey)
                                                                            : nullptr;
    const bool show = level && level->tutorial && !m_tutorialSkipped && !m_state.gameOver;
    wxSizer* sizer = m_tutorialBar->GetContainingSizer();
    if (!show) {
        if (sizer && sizer->IsShown(m_tutorialBar)) {
            sizer->Show(m_tutorialBar, false);
            m_gamePanel->Layout();
        }
        return;
    }

    auto colourName = [](GuessColor c) {
        return c == GuessColor::Green ? "brown" : c == GuessColor::Yellow ? "tan" : "black";
    };
    std::string tip;
    if (run.solvedCount == 1 && m_state.history.empty()) {
        tip = "\xE2\xAD\x90 Verse 2 of 3! Solve all 3 verses to pass the level. The fewer guesses you use, the "
              "more stars you earn (up to 3), plus bonus stars for things like solving a verse first try.";
    } else if (run.solvedCount == 2 && m_state.history.empty()) {
        tip = "\xF0\x9F\x8F\x81 Last verse! Pass the level to unlock the next place on the map. Your stars add up "
              "to open new places, and 4 stars on a level unlock its Hard Mode.";
    } else if (m_state.history.empty()) {
        GameRow* row = m_state.currentStage >= 0 && m_state.currentStage < (int)m_rows.size()
            ? m_rows[m_state.currentStage] : nullptr;
        const bool hasBook = row && !row->getBook().empty();
        int digits = 0;
        if (row) for (const auto& d : row->getDigits()) if (!d.empty()) ++digits;
        if (!hasBook) {
            tip = "\xF0\x9F\x91\x8B Welcome! The white box shows the first words of a Bible verse. Guess where "
                  "it's from: start by picking its book from the list in the first row. (In Story Mode the list "
                  "only has the books from this part of the story.)";
        } else if (digits < 4) {
            tip = "\xF0\x9F\x94\xA2 Now type the chapter and verse with the number keys: two digits each, so "
                  "chapter 1 verse 3 is 0 1 : 0 3. Del rubs a digit out.";
        } else {
            tip = "\xE2\x8F\x8E Press Enter (or the Submit key, under Del) to check your guess!";
        }
    } else {
        const GuessRecord& last = m_state.history.back();
        int rightDigits = 0, closeDigits = 0;
        for (GuessColor c : last.digitColors) {
            if (c == GuessColor::Green) ++rightDigits;
            else if (c == GuessColor::Yellow) ++closeDigits;
        }
        std::string book = std::string("Your book is ") + colourName(last.bookColor) + ": ";
        if (last.bookColor == GuessColor::Green) book += "that's the right book!";
        else if (last.bookColor == GuessColor::Yellow) book += m_state.hardMode
            ? "wrong book, but the same writer." : "wrong book, but the right area of the Bible.";
        else book += "wrong book, and a different area of the Bible.";
        tip = "\xF0\x9F\x8E\xA8 " + book + " Digits: brown is right and in the right place (you got " +
              std::to_string(rightDigits) + "), tan is in the answer but somewhere else (you got " +
              std::to_string(closeDigits) + "), black isn't in it.";
        if (m_state.history.size() >= 2) {
            tip += " The number keys keep each digit's best colour, and every guess shows more of the verse. "
                   "You have 7 tries.";
        } else {
            tip += " More of the verse shows after each guess, so look again!";
        }
    }
    m_tutorialText->SetLabel(wxString::FromUTF8(tip));
    if (sizer && !sizer->IsShown(m_tutorialBar)) sizer->Show(m_tutorialBar, true);
    m_tutorialBar->Layout();
    m_gamePanel->Layout();
}

void BibirbleWindow::UpdateStoryHud() {
    const StoryRun& run = m_story.Run();
    const StoryLevel* level = m_storyMap.FindLevel(run.levelKey);
    if (!level) return;
    const wxString dot = wxString::FromUTF8("  \xC2\xB7  ");  // ·
    wxString text = wxString::FromUTF8("\xF0\x9F\x93\x96 ") + wxString::FromUTF8(level->title) + dot +  // 📖
        wxString::Format("Verse %d of %d", run.solvedCount + 1, StoryProgress::kVersesPerLevel);
    if (run.hardMode) text += dot + "Hard Mode";
    m_storyHudText->SetLabel(text);
    m_storyHud->Layout();
}

void BibirbleWindow::HandleStoryVerseEnd(bool won) {
    const std::string levelKey = m_story.Run().levelKey;
    const StoryLevel* level = m_storyMap.FindLevel(levelKey);
    const wxString answer = wxString::Format("%s %d:%d",
        wxString::FromUTF8(BibleData::BookDisplayName(m_state.targetVerse.book)),
        m_state.targetVerse.chapter, m_state.targetVerse.verse);

    if (!won) {
        const bool hard = m_story.Run().hardMode;
        m_story.RecordFail();
        SaveStory();
        const int choice = wxMessageBox(
            "Out of guesses! The answer was " + answer + ".\n\n"
            "Retry the level? This verse will come back so you can try it again.",
            "Level failed", wxYES_NO | wxICON_INFORMATION, this);
        if (choice == wxYES) {
            OnStoryPlay(levelKey, hard);
        } else {
            ShowStoryMap();
        }
        return;
    }

    const int guesses = static_cast<int>(m_state.history.size());
    const bool finished = m_story.RecordVerseSolved(guesses);
    if (!finished) {
        SaveStory();
        wxMessageBox(wxString::Format("%s in %d %s! On to verse %d of %d.", answer, guesses,
                                      guesses == 1 ? "guess" : "guesses",
                                      m_story.Run().solvedCount + 1, StoryProgress::kVersesPerLevel),
                     "Verse solved", wxOK | wxICON_INFORMATION, this);
        ContinueStoryRun();
        return;
    }

    const bool passedInHardMode = m_story.Run().hardMode;  // RecordPass clears the run
    const PassResult r = m_story.RecordPass(m_storyMap, m_data, AllowMature());
    SaveStory();

    const wxString star = wxString::FromUTF8("\xE2\x98\x85");  // ★
    auto line = [&](bool got, const wxString& what) {
        return (got ? star : wxString("-")) + " " + what + "\n";
    };
    wxString msg = wxString::Format("Level complete!  %s\n\n", StarString(r.earned.Total(), level ? level->MaxStars() : 7));
    msg += wxString::Format("%s Guesses: %d of 3\n", star, r.earned.guess);
    if (level && level->allowHard) msg += line(r.earned.hard, "Hard Mode");
    if (level && level->allowFirstTry) msg += line(r.earned.firstTry, "A verse on the first try");
    if (level && level->allowNoRetry) msg += line(r.earned.noRetry, "No retry");
    if (level && level->allowPerfect) {
        msg += line(r.earned.perfect, wxString::Format("Perfect (pool %d / %d solved)", r.perfectSolved, r.perfectTotal));
    }
    msg += wxString::Format("\nBest on this level: %s", StarString(r.best.Total(), level ? level->MaxStars() : 7));
    if (r.hardModeUnlocked) msg += "\n\nHard Mode unlocked for this level!";
    int newBonus = 0;
    for (const auto& key : r.newlyUnlocked) {
        const StoryLevel* l = m_storyMap.FindLevel(key);
        if (l && l->isBonus) ++newBonus;
    }
    if (newBonus > 0) msg += wxString::FromUTF8("\n\n\xF0\x9F\x94\xAE A hidden prophecy level has appeared!");  // 🔮

    if (!level) {
        ShowStoryMap();
        return;
    }
    // Results and the rest of the story (with any puzzles) on one full
    // screen. Leaving it just goes to the map.
    m_storyScreen->ShowStory(wxString::FromUTF8(level->title), msg, level->outro, m_words, passedInHardMode,
                             [this]() { ShowStoryMap(); }, [this]() { ShowStoryMap(); });
    ShowOnly(m_storyScreen);
}
