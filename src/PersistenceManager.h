#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

// Small JSON file under wxStandardPaths' per-user data directory, standing in
// for the web version's localStorage: remembers the last daily play date (for
// the once-a-day lockout) and its verse, the last random seed (to prefill Settings), the
// Bible version, Story Mode progress, whether the colour guide was shown, and
// the update settings.
class PersistenceManager {
public:
    PersistenceManager();

    void Load();
    void Save() const;

    std::string GetLastPlayedDaily() const { return m_lastPlayedDaily; }
    void SetLastPlayedDaily(const std::string& localDateString);

    // The last finished Daily's verse and reference ("John 3:16 (WEB)"), shown
    // again if the Daily is opened the same day. Like the web's dailyAnswer.
    std::string GetLastDailyText() const { return m_lastDailyText; }
    std::string GetLastDailyReference() const { return m_lastDailyReference; }
    void SetLastDailyAnswer(const std::string& text, const std::string& reference);

    bool HasLastSeed() const { return m_hasLastSeed; }
    int64_t GetLastSeed() const { return m_lastSeed; }
    void SetLastSeed(int64_t seed);

    // The Bible version picked in Settings (BibleVersions.h id), "" if none yet.
    std::string GetBibleVersion() const { return m_bibleVersion; }
    void SetBibleVersion(const std::string& id);

    // The colour guide pops up on the first game only (saved as "seenColourGuide").
    bool GetSeenColourGuide() const { return m_seenColourGuide; }
    void SetSeenColourGuide();

    // Check GitHub for a new version on start (Settings; saved as "checkForUpdates", on by default).
    bool GetCheckForUpdates() const { return m_checkForUpdates; }
    void SetCheckForUpdates(bool on);

    // The release tag the player chose "Skip this version" for ("skippedUpdate").
    std::string GetSkippedUpdate() const { return m_skippedUpdate; }
    void SetSkippedUpdate(const std::string& tag);

    // Story Mode progress (StoryProgress::ToJson), saved under "story".
    const nlohmann::json& GetStory() const { return m_story; }
    void SetStory(const nlohmann::json& story);

    // The Michael Event's game (MichaelGame::ToJson), saved under "michaelEvent".
    const nlohmann::json& GetMichael() const { return m_michael; }
    void SetMichael(const nlohmann::json& game);

private:
    std::string ResolveFilePath() const;

    std::string m_filePath;
    std::string m_lastPlayedDaily;
    std::string m_lastDailyText;
    std::string m_lastDailyReference;
    bool m_hasLastSeed = false;
    int64_t m_lastSeed = 0;
    nlohmann::json m_story;
    nlohmann::json m_michael;
    std::string m_bibleVersion;
    bool m_seenColourGuide = false;
    bool m_checkForUpdates = true;
    std::string m_skippedUpdate;
};
