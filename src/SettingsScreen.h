#pragma once

#include <wx/wx.h>
#include <wx/scrolwin.h>
#include <functional>
#include <string>

// Bible version, Christmas verses (December only), Hard Mode, Useful-verses-only, Book hints and R18 mode toggles + seed entry/randomize/readout, matching the web
// version's Settings screen. Seed and hard-mode apply to the next game
// started, same as the web version. An Updates section shows the version and
// checks GitHub for a new one (src/Updater.h). A Credits section at the bottom names the
// Bible translations and everything else the game uses.
// Scrolls when it doesn't fit (e.g. a landscape window).
class SettingsScreen : public wxScrolledWindow {
public:
    using Callback = std::function<void()>;

    explicit SettingsScreen(wxWindow* parent);

    bool GetHardMode() const;
    bool GetUsefulOnly() const;
    // Book hints work in hard mode too (they follow authors there).
    bool GetBookHints() const;
    // R18 mode only turns on after a date-of-birth check (18 or older).
    bool GetR18Mode() const;
    // December only: Random games pick Christmas verses too. (December's
    // Daily is always a Christmas verse.)
    bool GetChristmasVerses() const;
    // The picked Bible version's id (BibleVersions.h).
    std::string GetBibleVersion() const;
    void SetBibleVersion(const std::string& id);
    wxString GetSeedText() const;
    void SetSeedText(const wxString& seed);
    void SetCurrentSeedDisplay(const wxString& seed);

    // Updates section: the "check when Bibirble starts" box and the "Check now" button.
    void SetCheckForUpdates(bool on);
    void SetOnCheckForUpdatesChanged(std::function<void(bool)> cb) { m_onCheckForUpdatesChanged = std::move(cb); }
    void SetOnCheckNow(Callback cb) { m_onCheckNow = std::move(cb); }

    void SetOnBack(Callback cb) { m_onBack = std::move(cb); }
    void SetOnRandomizeSeed(Callback cb) { m_onRandomizeSeed = std::move(cb); }

private:
    void SetupUi();

    wxChoice* m_versionChoice = nullptr;
    wxCheckBox* m_hardModeCheck = nullptr;
    wxCheckBox* m_usefulOnlyCheck = nullptr;
    wxCheckBox* m_bookHintsCheck = nullptr;
    wxCheckBox* m_r18Check = nullptr;
    wxCheckBox* m_christmasCheck = nullptr;
    bool m_r18Verified = false;

    bool VerifyAge();
    wxTextCtrl* m_seedInput = nullptr;
    wxStaticText* m_currentSeedDisplay = nullptr;

    wxCheckBox* m_checkUpdatesCheck = nullptr;

    Callback m_onBack;
    Callback m_onCheckNow;
    std::function<void(bool)> m_onCheckForUpdatesChanged;
    Callback m_onRandomizeSeed;
};
