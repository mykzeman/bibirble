#include "AppVersion.h"

#include <cctype>

#include "Version.h"

std::optional<AppVersion> AppVersion::Parse(const std::string& tag) {
    size_t i = 0;
    if (i < tag.size() && (tag[i] == 'v' || tag[i] == 'V')) ++i;
    AppVersion v;
    int* parts[] = {&v.major, &v.minor, &v.patch};
    int count = 0;
    while (count < 3) {
        if (i >= tag.size() || !std::isdigit(static_cast<unsigned char>(tag[i]))) break;
        int n = 0;
        while (i < tag.size() && std::isdigit(static_cast<unsigned char>(tag[i]))) {
            n = n * 10 + (tag[i] - '0');
            if (n > 100000) return std::nullopt;
            ++i;
        }
        *parts[count++] = n;
        if (i < tag.size() && tag[i] == '.' && count < 3) ++i; else break;
    }
    if (count < 2) return std::nullopt;  // need at least major.minor
    if (i < tag.size()) {
        if (tag[i] != '-' && tag[i] != ' ') return std::nullopt;
        ++i;
        for (; i < tag.size(); ++i) {
            const unsigned char c = static_cast<unsigned char>(tag[i]);
            if (!std::isalnum(c) && c != '.') return std::nullopt;
            v.label += static_cast<char>(std::tolower(c));
        }
        if (v.label.empty()) return std::nullopt;
    }
    return v;
}

AppVersion AppVersion::Current() {
    AppVersion v;
    v.major = BIBIRBLE_VERSION_MAJOR;
    v.minor = BIBIRBLE_VERSION_MINOR;
    v.patch = BIBIRBLE_VERSION_PATCH;
    v.label = BIBIRBLE_VERSION_LABEL;
    return v;
}

int AppVersion::Compare(const AppVersion& o) const {
    if (major != o.major) return major < o.major ? -1 : 1;
    if (minor != o.minor) return minor < o.minor ? -1 : 1;
    if (patch != o.patch) return patch < o.patch ? -1 : 1;
    if (label == o.label) return 0;
    if (label.empty()) return 1;    // a full release beats its alpha/beta
    if (o.label.empty()) return -1;
    return label < o.label ? -1 : 1;
}

std::string AppVersion::DisplayName() const {
    std::string s = std::to_string(major) + "." + std::to_string(minor);
    if (patch != 0) s += "." + std::to_string(patch);
    if (!label.empty()) s += " " + label;
    return s;
}

std::string PlatformAssetName() {
#if defined(_WIN32)
    return "Bibirble.exe";
#elif defined(__linux__) && defined(__x86_64__)
    return "Bibirble-linux-x86_64";
#else
    return "";
#endif
}

std::optional<ReleaseInfo> PickNewestRelease(const nlohmann::json& releases,
                                             const AppVersion& current,
                                             const std::string& assetName) {
    if (!releases.is_array()) return std::nullopt;
    std::optional<ReleaseInfo> best;
    for (const auto& r : releases) {
        if (!r.is_object() || r.value("draft", false)) continue;
        const auto version = AppVersion::Parse(r.value("tag_name", ""));
        if (!version || !(current < *version)) continue;
        if (best && !(best->version < *version)) continue;
        ReleaseInfo info;
        info.version = *version;
        info.tag = r.value("tag_name", "");
        info.pageUrl = r.value("html_url", "");
        info.notes = r.contains("body") && r["body"].is_string() ? r["body"].get<std::string>() : "";
        if (r.contains("assets") && r["assets"].is_array() && !assetName.empty()) {
            for (const auto& a : r["assets"]) {
                if (a.is_object() && a.value("name", "") == assetName) {
                    info.downloadUrl = a.value("browser_download_url", "");
                }
            }
        }
        best = info;
    }
    return best;
}
