#pragma once

#include <memory>

#include <wx/progdlg.h>
#include <wx/timer.h>
#include <wx/webrequest.h>
#include <wx/wx.h>

#include "AppVersion.h"
#include "PersistenceManager.h"

// Checks GitHub's releases for a newer Bibirble, offers it, and installs it:
// it downloads the new program next to the running one, swaps them
// (Bibirble -> Bibirble.old, the download -> Bibirble) and restarts. A running
// program can be renamed on Windows and Linux, just not overwritten; the .old
// file is deleted on the next start (CleanUpOldVersion). If the folder can't be
// written to, or the release has no file for this computer, it opens the
// release's web page instead. Version picking (no wx) is in src/AppVersion.h.
class Updater : public wxEvtHandler {
public:
    Updater(wxWindow* parent, PersistenceManager& prefs);
    ~Updater() override;

    // userAsked: the Settings button. Then it also says "you're up to date" or
    // that it couldn't check, and offers a version the player skipped before.
    void Check(bool userAsked);

    // Deletes the Bibirble.old left behind by the last update.
    static void CleanUpOldVersion();

    // GitHub's release list (or $BIBIRBLE_RELEASES_URL, for testing).
    static wxString ReleasesApiUrl();

private:
    enum class Stage { Idle, Checking, Downloading };

    void OnRequestState(wxWebRequestEvent& event);
    void OnCheckDone(const wxString& body);
    void OfferUpdate(const ReleaseInfo& release);
    void StartDownload();
    void OnProgressTimer(wxTimerEvent& event);
    void FinishDownload(const wxString& downloadedFile);
    bool InstallAndRestart(const wxString& downloadedFile, wxString& error);
    void OpenReleasePage(const wxString& why);

    wxWindow* m_parent;
    PersistenceManager& m_prefs;
    wxWebRequest m_request;
    Stage m_stage = Stage::Idle;
    bool m_userAsked = false;
    ReleaseInfo m_release;
    std::unique_ptr<wxProgressDialog> m_progress;
    wxTimer m_progressTimer;
};
