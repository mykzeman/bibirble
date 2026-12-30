#include "SettingsScreen.h"
#include "Theme.h"
#include "WrappingText.h"

#include <wx/datectrl.h>
#include <wx/datetime.h>

#include "AgeCheck.h"
#include "AppVersion.h"
#include "BibleVersions.h"

namespace {
void StyleButton(wxButton* btn) {
    btn->SetBackgroundColour(Theme::Accent());
    btn->SetForegroundColour(Theme::AccentText());
    wxFont btnFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    btn->SetFont(btnFont);
}
}  // namespace

SettingsScreen::SettingsScreen(wxWindow* parent) : wxScrolledWindow(parent) {
    SetScrollRate(0, 10);
    SetupUi();
}

void SettingsScreen::SetupUi() {
    wxColour bgColor = Theme::Background();
    SetBackgroundColour(bgColor);

    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer* header = new wxBoxSizer(wxHORIZONTAL);
    wxButton* backBtn = new wxButton(this, wxID_ANY, "Back");
    StyleButton(backBtn);
    backBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onBack) m_onBack();
    });
    header->Add(backBtn, 0, wxALL, 5);

    wxStaticText* title = new wxStaticText(this, wxID_ANY, "Settings");
    wxFont titleFont(16, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD);
    title->SetFont(titleFont);
    header->Add(title, 0, wxALIGN_CENTER_VERTICAL | wxALL, 5);
    layout->Add(header, 0, wxEXPAND);

    wxPanel* card = new wxPanel(this);
    card->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* cardLayout = new wxBoxSizer(wxVERTICAL);

    // Bible version: which translation's verses the games use.
    wxBoxSizer* versionRow = new wxBoxSizer(wxHORIZONTAL);
    versionRow->Add(new wxStaticText(card, wxID_ANY, "Bible version"), 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_versionChoice = new wxChoice(card, wxID_ANY);
    for (const auto& v : BibleVersions()) {
        m_versionChoice->Append(wxString::FromUTF8(std::string(v.name) + " (" + v.shortName + ")"));
    }
    m_versionChoice->SetSelection(0);
    // Some version names are long: let the list shrink with the window
    // (the full name still shows when it's opened) instead of setting the
    // screen's minimum width.
    m_versionChoice->SetMinSize(FromDIP(wxSize(120, -1)));
    versionRow->Add(m_versionChoice, 2, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(versionRow, 0, wxEXPAND);

    // Christmas and Lent only: the season's verses for Random games too.
    if (Theme::SeasonNow() != Season::None) {
        wxBoxSizer* seasonRow = new wxBoxSizer(wxHORIZONTAL);
        WrappingText* seasonLabel = new WrappingText(card, wxString::FromUTF8(
            Theme::SeasonNow() == Season::Lent
            ? "\xE2\x9C\x9D\xEF\xB8\x8E Lent verses (Random games pick Lent verses too; "
              "the Daily is always one until Easter)"
            : "\xF0\x9F\x8E\x84 Christmas verses (Random games pick Christmas verses too; "
              "the Daily is always one at Christmas)"));
        seasonRow->Add(seasonLabel, 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
        m_seasonCheck = new wxCheckBox(card, wxID_ANY, "");
        m_seasonCheck->SetValue(true);
        seasonRow->Add(m_seasonCheck, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
        cardLayout->Add(seasonRow, 0, wxEXPAND);
    }

    wxBoxSizer* hardModeRow = new wxBoxSizer(wxHORIZONTAL);
    hardModeRow->Add(new wxStaticText(card, wxID_ANY, "Hard mode"), 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_hardModeCheck = new wxCheckBox(card, wxID_ANY, "");
    hardModeRow->Add(m_hardModeCheck, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(hardModeRow, 0, wxEXPAND);

    wxBoxSizer* usefulRow = new wxBoxSizer(wxHORIZONTAL);
    usefulRow->Add(new wxStaticText(card, wxID_ANY, "Useful verses only"), 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_usefulOnlyCheck = new wxCheckBox(card, wxID_ANY, "");
    usefulRow->Add(m_usefulOnlyCheck, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(usefulRow, 0, wxEXPAND);

    wxBoxSizer* hintsRow = new wxBoxSizer(wxHORIZONTAL);
    WrappingText* hintsLabel = new WrappingText(card,
        "Book hints (narrows the book list using your clues; works in hard mode too)");
    hintsRow->Add(hintsLabel, 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_bookHintsCheck = new wxCheckBox(card, wxID_ANY, "");
    hintsRow->Add(m_bookHintsCheck, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(hintsRow, 0, wxEXPAND);

    wxBoxSizer* r18Row = new wxBoxSizer(wxHORIZONTAL);
    WrappingText* r18Label = new WrappingText(card,
        "R18 mode (lets Daily and Random games pick verses with mature content; "
        "18+ only; Useful verses only always stays family friendly)");
    r18Row->Add(r18Label, 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_r18Check = new wxCheckBox(card, wxID_ANY, "");
    r18Row->Add(m_r18Check, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(r18Row, 0, wxEXPAND);

    m_r18Check->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent& event) {
        if (m_r18Check->GetValue() && !m_r18Verified && !VerifyAge()) {
            m_r18Check->SetValue(false);
        }
        event.Skip();
    });


    wxBoxSizer* seedRow = new wxBoxSizer(wxHORIZONTAL);
    seedRow->Add(new wxStaticText(card, wxID_ANY, "Random seed"), 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_seedInput = new wxTextCtrl(card, wxID_ANY, "", wxDefaultPosition, wxSize(150, -1));
    m_seedInput->SetHint("enter seed");
    seedRow->Add(m_seedInput, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(seedRow, 0, wxEXPAND);

    wxBoxSizer* currentSeedRow = new wxBoxSizer(wxHORIZONTAL);
    currentSeedRow->Add(new wxStaticText(card, wxID_ANY, "Current seed"), 1, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_currentSeedDisplay = new wxStaticText(card, wxID_ANY, "none");
    currentSeedRow->Add(m_currentSeedDisplay, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    cardLayout->Add(currentSeedRow, 0, wxEXPAND);

    wxButton* randomizeBtn = new wxButton(card, wxID_ANY, "Randomize Seed");
    StyleButton(randomizeBtn);
    randomizeBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onRandomizeSeed) m_onRandomizeSeed();
    });
    cardLayout->Add(randomizeBtn, 0, wxALIGN_CENTER | wxALL, 8);

    WrappingText* note = new WrappingText(card,
        "Bible version, seed settings, Christmas and Lent verses, hard mode, useful verses only, book hints, and R18 mode apply to the next game you start. "
        "You can return here anytime.");
    cardLayout->Add(note, 0, wxEXPAND | wxALL, 8);

    card->SetSizer(cardLayout);
    layout->Add(card, 0, wxEXPAND | wxALL, 10);

    // Updates
    wxPanel* updates = new wxPanel(this);
    updates->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* updatesLayout = new wxBoxSizer(wxVERTICAL);
    wxStaticText* updatesTitle = new wxStaticText(updates, wxID_ANY, "Updates");
    updatesTitle->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    updatesLayout->Add(updatesTitle, 0, wxALL, 8);
    updatesLayout->Add(new WrappingText(updates, wxString::FromUTF8(
                           "\xF0\x9F\x8F\xB7 You have Bibirble v" + AppVersion::Current().DisplayName() + ".")),
                       0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    wxBoxSizer* autoRow = new wxBoxSizer(wxHORIZONTAL);
    autoRow->Add(new WrappingText(updates, "Check for updates when Bibirble starts"), 1,
                 wxALIGN_CENTER_VERTICAL | wxALL, 8);
    m_checkUpdatesCheck = new wxCheckBox(updates, wxID_ANY, "");
    m_checkUpdatesCheck->SetValue(true);
    m_checkUpdatesCheck->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) {
        if (m_onCheckForUpdatesChanged) m_onCheckForUpdatesChanged(m_checkUpdatesCheck->GetValue());
    });
    autoRow->Add(m_checkUpdatesCheck, 0, wxALIGN_CENTER_VERTICAL | wxALL, 8);
    updatesLayout->Add(autoRow, 0, wxEXPAND);
    wxButton* checkNowBtn = new wxButton(updates, wxID_ANY, "Check for updates now");
    StyleButton(checkNowBtn);
    checkNowBtn->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
        if (m_onCheckNow) m_onCheckNow();
    });
    updatesLayout->Add(checkNowBtn, 0, wxALIGN_CENTER | wxALL, 8);
    updates->SetSizer(updatesLayout);
    layout->Add(updates, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    // Credits
    wxPanel* credits = new wxPanel(this);
    credits->SetBackgroundColour(*wxWHITE);
    wxBoxSizer* creditsLayout = new wxBoxSizer(wxVERTICAL);
    wxStaticText* creditsTitle = new wxStaticText(credits, wxID_ANY, "Credits");
    creditsTitle->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD));
    creditsLayout->Add(creditsTitle, 0, wxALL, 8);
    for (const char* line : {
             "\xF0\x9F\x93\x96 Bible text: every version is in the public domain.",
             "\xF0\x9F\x93\x82 Verse data: the World English Bible from world-english-bible by "
             "TehShrike; the Catholic Public Domain Version by Ronald L. Conte Jr.; every other "
             "version from eBible.org (via the Free Use Bible API, bible.helloao.org).",
             "\xF0\x9F\x94\xA4 Story puzzle words: the ENABLE word list (public domain).",
             "\xF0\x9F\x8E\xA8 App icon and original game: Bibirble for the web.",
             "\xF0\x9F\x9B\xA0 Built with wxWidgets and JSON for Modern C++ (nlohmann/json) by Niels Lohmann.",
         }) {
        WrappingText* item = new WrappingText(credits, wxString::FromUTF8(line));
        creditsLayout->Add(item, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 8);
    }
    credits->SetSizer(creditsLayout);
    layout->Add(credits, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

    SetSizer(layout);
}

std::string SettingsScreen::GetBibleVersion() const {
    const int i = m_versionChoice ? m_versionChoice->GetSelection() : 0;
    const auto& versions = BibleVersions();
    return versions[(i >= 0 && i < (int)versions.size()) ? i : 0].id;
}

void SettingsScreen::SetBibleVersion(const std::string& id) {
    if (!m_versionChoice) return;
    const auto& versions = BibleVersions();
    for (size_t i = 0; i < versions.size(); ++i) {
        if (id == versions[i].id) m_versionChoice->SetSelection(static_cast<int>(i));
    }
}

bool SettingsScreen::GetHardMode() const {
    return m_hardModeCheck && m_hardModeCheck->GetValue();
}

bool SettingsScreen::GetUsefulOnly() const {
    return m_usefulOnlyCheck && m_usefulOnlyCheck->GetValue();
}

bool SettingsScreen::GetBookHints() const {
    return m_bookHintsCheck && m_bookHintsCheck->GetValue();
}

bool SettingsScreen::GetR18Mode() const {
    return m_r18Check && m_r18Check->GetValue() && m_r18Verified;
}

bool SettingsScreen::GetSeasonVerses() const {
    return m_seasonCheck && m_seasonCheck->GetValue();
}

bool SettingsScreen::VerifyAge() {
    wxDialog dlg(this, wxID_ANY, "R18 mode");
    wxBoxSizer* layout = new wxBoxSizer(wxVERTICAL);
    layout->Add(new wxStaticText(&dlg, wxID_ANY, "Pick your date of birth:"), 0, wxALL, 10);

    wxDateTime today = wxDateTime::Today();
    wxDatePickerCtrl* picker = new wxDatePickerCtrl(&dlg, wxID_ANY, today, wxDefaultPosition,
                                                    wxDefaultSize, wxDP_DROPDOWN | wxDP_SHOWCENTURY);
    picker->SetRange(wxDateTime(1, wxDateTime::Jan, 1900), today);
    layout->Add(picker, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);
    layout->Add(dlg.CreateButtonSizer(wxOK | wxCANCEL), 0, wxEXPAND | wxALL, 10);
    dlg.SetSizerAndFit(layout);
    dlg.CentreOnParent();

    if (dlg.ShowModal() != wxID_OK) return false;

    wxDateTime birth = picker->GetValue();
    int age = -1;
    if (birth.IsValid() && birth <= today) {
        age = AgeOnDate(birth.GetYear(), birth.GetMonth() + 1, birth.GetDay(),
                        today.GetYear(), today.GetMonth() + 1, today.GetDay());
    }

    if (age < 0) {
        wxMessageBox("Please pick a valid date of birth.", "R18 mode",
                     wxOK | wxICON_WARNING, this);
        return false;
    }
    if (age < kR18MinimumAge) {
        wxMessageBox("Sorry, R18 mode is only for players 18 or older.", "R18 mode",
                     wxOK | wxICON_INFORMATION, this);
        return false;
    }
    m_r18Verified = true;
    return true;
}

wxString SettingsScreen::GetSeedText() const {
    return m_seedInput ? m_seedInput->GetValue().Trim(true).Trim(false) : wxString();
}

void SettingsScreen::SetSeedText(const wxString& seed) {
    if (m_seedInput) m_seedInput->SetValue(seed);
}

void SettingsScreen::SetCurrentSeedDisplay(const wxString& seed) {
    if (!m_currentSeedDisplay) return;
    m_currentSeedDisplay->SetLabel(seed.IsEmpty() ? "none" : seed);
    // The label can grow (e.g. "none" -> a 9-digit seed); reflow so the sizer
    // gives it enough room instead of clipping the new text.
    m_currentSeedDisplay->InvalidateBestSize();
    Layout();
}

void SettingsScreen::SetCheckForUpdates(bool on) {
    if (m_checkUpdatesCheck) m_checkUpdatesCheck->SetValue(on);
}
