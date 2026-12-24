#include "PersistenceManager.h"

#include <fstream>

#include <nlohmann/json.hpp>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/stdpaths.h>

using json = nlohmann::json;

PersistenceManager::PersistenceManager() {
    m_filePath = ResolveFilePath();
}

std::string PersistenceManager::ResolveFilePath() const {
    wxString dir = wxStandardPaths::Get().GetUserDataDir();
    wxFileName::Mkdir(dir, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL);
    wxFileName path(dir, "bibirble_state.json");
    return std::string(path.GetFullPath().mb_str());
}

void PersistenceManager::Load() {
    std::ifstream file(m_filePath);
    if (!file.is_open()) return;

    try {
        json data;
        file >> data;
        m_lastPlayedDaily = data.value("lastPlayedDaily", "");
        m_lastDailyText = data.value("lastDailyText", "");
        m_lastDailyReference = data.value("lastDailyReference", "");
        if (data.contains("lastSeed") && !data["lastSeed"].is_null()) {
            m_lastSeed = data["lastSeed"].get<int64_t>();
            m_hasLastSeed = true;
        }
        if (data.contains("story")) m_story = data["story"];
        if (data.contains("michaelEvent")) m_michael = data["michaelEvent"];
        m_bibleVersion = data.value("bibleVersion", "");
        m_seenColourGuide = data.value("seenColourGuide", false);
        m_checkForUpdates = data.value("checkForUpdates", true);
        m_skippedUpdate = data.value("skippedUpdate", "");
    } catch (...) {
        // Corrupt or unreadable state file: start fresh rather than crash.
    }
}

void PersistenceManager::Save() const {
    json data;
    data["lastPlayedDaily"] = m_lastPlayedDaily;
    if (!m_lastDailyText.empty()) {
        data["lastDailyText"] = m_lastDailyText;
        data["lastDailyReference"] = m_lastDailyReference;
    }
    if (m_hasLastSeed) {
        data["lastSeed"] = m_lastSeed;
    }
    if (!m_story.is_null()) data["story"] = m_story;
    if (!m_michael.is_null()) data["michaelEvent"] = m_michael;
    if (!m_bibleVersion.empty()) data["bibleVersion"] = m_bibleVersion;
    if (m_seenColourGuide) data["seenColourGuide"] = true;
    if (!m_checkForUpdates) data["checkForUpdates"] = false;
    if (!m_skippedUpdate.empty()) data["skippedUpdate"] = m_skippedUpdate;

    std::ofstream file(m_filePath);
    if (!file.is_open()) return;
    file << data.dump(2);
}

void PersistenceManager::SetLastPlayedDaily(const std::string& localDateString) {
    m_lastPlayedDaily = localDateString;
    Save();
}

void PersistenceManager::SetLastDailyAnswer(const std::string& text, const std::string& reference) {
    m_lastDailyText = text;
    m_lastDailyReference = reference;
    Save();
}

void PersistenceManager::SetLastSeed(int64_t seed) {
    m_lastSeed = seed;
    m_hasLastSeed = true;
    Save();
}

void PersistenceManager::SetStory(const nlohmann::json& story) {
    m_story = story;
    Save();
}

void PersistenceManager::SetMichael(const nlohmann::json& game) {
    m_michael = game;
    Save();
}

void PersistenceManager::SetBibleVersion(const std::string& id) {
    m_bibleVersion = id;
    Save();
}

void PersistenceManager::SetSeenColourGuide() {
    m_seenColourGuide = true;
    Save();
}

void PersistenceManager::SetCheckForUpdates(bool on) {
    m_checkForUpdates = on;
    Save();
}

void PersistenceManager::SetSkippedUpdate(const std::string& tag) {
    m_skippedUpdate = tag;
    Save();
}
