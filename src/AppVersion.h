#pragma once

#include <optional>
#include <string>

#include <nlohmann/json.hpp>

// Version numbers and picking an update from GitHub's release list (no wx, so
// tests/update_tests.cpp can check it). The window side is src/Updater.h/cpp.
struct AppVersion {
    int major = 0;
    int minor = 0;
    int patch = 0;
    std::string label;  // "alpha", "beta", "rc1"; "" for a full release

    // Reads "v0.5.0-alpha", "0.5-alpha", "v1.2.3" (a missing patch is 0).
    static std::optional<AppVersion> Parse(const std::string& tag);
    // The version this program was built as (Version.h).
    static AppVersion Current();

    // <0, 0 or >0. A labelled version comes before the same number without one
    // (0.5.0-alpha < 0.5.0), and labels sort alphabetically (alpha < beta < rc).
    int Compare(const AppVersion& other) const;
    bool operator<(const AppVersion& o) const { return Compare(o) < 0; }
    bool operator==(const AppVersion& o) const { return Compare(o) == 0; }

    // "0.5 alpha", "1.2.3": the patch only shows when it isn't 0.
    std::string DisplayName() const;
};

// A newer release found on GitHub.
struct ReleaseInfo {
    AppVersion version;
    std::string tag;          // "v0.6.0-alpha"
    std::string pageUrl;      // the release's web page
    std::string downloadUrl;  // this platform's program file, "" if it has none
    std::string notes;        // the release's description
};

// The program file each release carries for this platform: "Bibirble.exe" on
// Windows, "Bibirble-linux-x86_64" on Linux, "" elsewhere.
std::string PlatformAssetName();

// The newest release in GitHub's /releases list that is newer than `current`.
// Drafts and tags that aren't version numbers are skipped. downloadUrl is the
// asset called `assetName`, if the release has one.
std::optional<ReleaseInfo> PickNewestRelease(const nlohmann::json& releases,
                                             const AppVersion& current,
                                             const std::string& assetName);
