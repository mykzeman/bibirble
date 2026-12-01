#include "Updater.h"

#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/utils.h>

#include <nlohmann/json.hpp>

namespace {
wxString U(const std::string& s) { return wxString::FromUTF8(s); }

wxString ExePath() { return wxStandardPaths::Get().GetExecutablePath(); }

// A real Bibirble is many MB (every Bible version is inside it); anything tiny
// is an error page, not a program.
constexpr wxFileOffset kMinProgramSize = 1024 * 1024;
}  // namespace

wxString Updater::ReleasesApiUrl() {
    // BIBIRBLE_RELEASES_URL points it at a test server instead of GitHub.
    wxString url;
    if (wxGetEnv("BIBIRBLE_RELEASES_URL", &url) && !url.empty()) return url;
    return "https://api.github.com/repos/mykzeman/bibirble/releases?per_page=20";
}

Updater::Updater(wxWindow* parent, PersistenceManager& prefs)
    : m_parent(parent), m_prefs(prefs), m_progressTimer(this) {
    Bind(wxEVT_WEBREQUEST_STATE, &Updater::OnRequestState, this);
    Bind(wxEVT_TIMER, &Updater::OnProgressTimer, this, m_progressTimer.GetId());
}

Updater::~Updater() {
    m_progressTimer.Stop();
    if (m_request.IsOk() && m_request.GetState() == wxWebRequest::State_Active) m_request.Cancel();
}

void Updater::CleanUpOldVersion() {
    const wxString old = ExePath() + ".old";
    if (wxFileExists(old)) wxRemoveFile(old);  // may still be locked: next start tries again
}

void Updater::Check(bool userAsked) {
    if (m_stage != Stage::Idle) return;
    m_userAsked = userAsked;
    m_request = wxWebSession::GetDefault().CreateRequest(this, ReleasesApiUrl());
    if (!m_request.IsOk()) {
        if (userAsked) wxMessageBox("This computer can't check for updates.", "Updates", wxOK | wxICON_WARNING, m_parent);
        return;
    }
    // GitHub's API turns away requests without a User-Agent.
    m_request.SetHeader("User-Agent", "Bibirble-Updater");
    m_request.SetHeader("Accept", "application/vnd.github+json");
    m_stage = Stage::Checking;
    m_request.Start();
}

void Updater::OnRequestState(wxWebRequestEvent& event) {
    const wxWebRequest::State state = event.GetState();
    if (state == wxWebRequest::State_Active || state == wxWebRequest::State_Idle ||
        state == wxWebRequest::State_Unauthorized) {
        if (state == wxWebRequest::State_Unauthorized) m_request.Cancel();
        return;
    }
    const Stage stage = m_stage;
    m_stage = Stage::Idle;

    if (stage == Stage::Checking) {
        if (state == wxWebRequest::State_Completed && event.GetResponse().GetStatus() == 200) {
            OnCheckDone(event.GetResponse().AsString());
        } else if (m_userAsked) {
            wxMessageBox("Couldn't check for updates. Are you online?\n\n" + event.GetErrorDescription(),
                         "Updates", wxOK | wxICON_WARNING, m_parent);
        }
        return;
    }

    if (stage == Stage::Downloading) {
        m_progressTimer.Stop();
        m_progress.reset();
        if (state == wxWebRequest::State_Completed && event.GetResponse().GetStatus() == 200) {
            // The download's temporary file is deleted once this handler returns.
            FinishDownload(event.GetDataFile());
        } else if (state == wxWebRequest::State_Failed) {
            OpenReleasePage("The download didn't finish (" + event.GetErrorDescription() + ").");
        } else if (state == wxWebRequest::State_Completed) {
            OpenReleasePage(wxString::Format("The download didn't work (error %d).",
                                             event.GetResponse().GetStatus()));
        }
        // State_Cancelled: the player pressed Cancel; nothing to say.
    }
}

void Updater::OnCheckDone(const wxString& body) {
    nlohmann::json releases;
    try {
        releases = nlohmann::json::parse(std::string(body.utf8_str()));
    } catch (...) {
        if (m_userAsked) wxMessageBox("Couldn't read GitHub's answer.", "Updates", wxOK | wxICON_WARNING, m_parent);
        return;
    }
    const AppVersion current = AppVersion::Current();
    const auto newest = PickNewestRelease(releases, current, PlatformAssetName());
    if (!newest) {
        if (m_userAsked) {
            wxMessageBox(U("\xE2\x9C\x85 You have the newest Bibirble (v" + current.DisplayName() + ")."),
                         "Updates", wxOK | wxICON_INFORMATION, m_parent);
        }
        return;
    }
    if (!m_userAsked && newest->tag == m_prefs.GetSkippedUpdate()) return;
    OfferUpdate(*newest);
}

void Updater::OfferUpdate(const ReleaseInfo& release) {
    m_release = release;
    std::string notes = release.notes;
    if (notes.size() > 600) notes = notes.substr(0, 600) + "...";
    std::string message = "\xF0\x9F\x8E\x89 Bibirble v" + release.version.DisplayName() +
                          " is out! You have v" + AppVersion::Current().DisplayName() + ".";
    if (!notes.empty()) message += "\n\nWhat's new:\n" + notes;

    wxMessageDialog dlg(m_parent, U(message), "Update ready", wxYES_NO | wxCANCEL | wxICON_INFORMATION);
    const bool canInstall = !release.downloadUrl.empty();
    dlg.SetYesNoCancelLabels(canInstall ? "Update now" : "Open download page", "Later", "Skip this version");
    switch (dlg.ShowModal()) {
        case wxID_YES:
            if (canInstall) StartDownload();
            else OpenReleasePage("");
            break;
        case wxID_CANCEL:
            m_prefs.SetSkippedUpdate(release.tag);
            break;
        default:
            break;
    }
}

void Updater::StartDownload() {
    m_request = wxWebSession::GetDefault().CreateRequest(this, U(m_release.downloadUrl));
    if (!m_request.IsOk()) {
        OpenReleasePage("This computer can't download it.");
        return;
    }
    m_request.SetHeader("User-Agent", "Bibirble-Updater");
    m_request.SetStorage(wxWebRequest::Storage_File);
    m_stage = Stage::Downloading;
    m_progress = std::make_unique<wxProgressDialog>(
        "Updating Bibirble", U("Downloading v" + m_release.version.DisplayName() + "..."), 100, m_parent,
        wxPD_APP_MODAL | wxPD_CAN_ABORT | wxPD_AUTO_HIDE | wxPD_SMOOTH);
    m_request.Start();
    m_progressTimer.Start(150);
}

void Updater::OnProgressTimer(wxTimerEvent&) {
    if (!m_progress || m_stage != Stage::Downloading) return;
    const wxFileOffset got = m_request.GetBytesReceived();
    const wxFileOffset total = m_request.GetBytesExpectedToReceive();
    bool keepGoing;
    if (total > 0) {
        const int pct = static_cast<int>(std::min<wxFileOffset>(99, got * 100 / total));
        keepGoing = m_progress->Update(pct, wxString::Format("Downloading v%s... %.1f of %.1f MB",
                                                             U(m_release.version.DisplayName()),
                                                             got / 1048576.0, total / 1048576.0));
    } else {
        keepGoing = m_progress->Pulse();
    }
    if (!keepGoing) {
        m_progressTimer.Stop();
        m_progress.reset();
        m_request.Cancel();
    }
}

void Updater::FinishDownload(const wxString& downloadedFile) {
    wxString error;
    if (InstallAndRestart(downloadedFile, error)) return;
    OpenReleasePage(error);
}

bool Updater::InstallAndRestart(const wxString& downloadedFile, wxString& error) {
    const wxString exe = ExePath();
    const wxString fresh = exe + ".new";
    const wxString old = exe + ".old";

    if (!wxFileExists(downloadedFile) || wxFileName::GetSize(downloadedFile) < kMinProgramSize) {
        error = "The download looks broken.";
        return false;
    }
    // Copy next to the program first: the download sits in the temp folder,
    // which may be another drive, where a rename can't reach.
    if (!wxCopyFile(downloadedFile, fresh, true)) {
        error = "Bibirble can't write to its own folder (" + wxFileName(exe).GetPath() + ").";
        return false;
    }
    if (wxFileExists(old)) wxRemoveFile(old);
    if (!wxRenameFile(exe, old, true)) {
        wxRemoveFile(fresh);
        error = "Bibirble couldn't move its old version out of the way.";
        return false;
    }
    if (!wxRenameFile(fresh, exe, true)) {
        wxRenameFile(old, exe, true);  // put the old one back
        wxRemoveFile(fresh);
        error = "Bibirble couldn't put the new version in place.";
        return false;
    }
#ifndef __WINDOWS__
    wxFileName(exe).SetPermissions(wxPOSIX_USER_READ | wxPOSIX_USER_WRITE | wxPOSIX_USER_EXECUTE |
                                   wxPOSIX_GROUP_READ | wxPOSIX_GROUP_EXECUTE |
                                   wxPOSIX_OTHERS_READ | wxPOSIX_OTHERS_EXECUTE);
#endif
    m_prefs.SetSkippedUpdate("");
    wxMessageBox(U("\xE2\x9C\x85 Bibirble v" + m_release.version.DisplayName() + " is installed. It will restart now."),
                 "Update installed", wxOK | wxICON_INFORMATION, m_parent);
    if (wxExecute("\"" + exe + "\"", wxEXEC_ASYNC) == 0) {
        wxMessageBox("Please start Bibirble again to use the new version.", "Update installed",
                     wxOK | wxICON_INFORMATION, m_parent);
    }
    if (wxWindow* top = wxGetTopLevelParent(m_parent)) top->Close(true);
    return true;
}

void Updater::OpenReleasePage(const wxString& why) {
    if (!why.empty()) {
        if (wxMessageBox(why + "\n\nOpen the download page to get it yourself?", "Update",
                         wxYES_NO | wxICON_WARNING, m_parent) != wxYES) {
            return;
        }
    }
    const std::string url = m_release.pageUrl.empty()
                                ? "https://github.com/mykzeman/bibirble/releases"
                                : m_release.pageUrl;
    wxLaunchDefaultBrowser(U(url));
}
