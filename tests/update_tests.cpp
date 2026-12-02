// Updater logic tests (no wx, no network). Built by CMake as `update_tests`,
// run with ctest. Checks src/AppVersion.h: reading version tags, ordering
// them, and picking the newest release from a GitHub-style /releases list.
#include "AppVersion.h"

#include <cstdio>

namespace {
int g_failures = 0;
int g_checks = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_failures; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

AppVersion V(const char* tag) { return *AppVersion::Parse(tag); }

void TestParse() {
    auto a = AppVersion::Parse("v0.5.0-alpha");
    CHECK(a && a->major == 0 && a->minor == 5 && a->patch == 0 && a->label == "alpha");
    auto b = AppVersion::Parse("1.2");
    CHECK(b && b->major == 1 && b->minor == 2 && b->patch == 0 && b->label.empty());
    CHECK(AppVersion::Parse("V2.0.1-RC1")->label == "rc1");
    CHECK(!AppVersion::Parse(""));
    CHECK(!AppVersion::Parse("v1"));
    CHECK(!AppVersion::Parse("nightly"));
    CHECK(!AppVersion::Parse("v1.0-"));
    CHECK(!AppVersion::Parse("v1.0.0-al/pha"));
}

void TestOrder() {
    CHECK(V("v0.5.0-alpha") < V("v0.5.1-alpha"));
    CHECK(V("v0.5.0-alpha") < V("v0.5.0-beta"));
    CHECK(V("v0.5.0-beta") < V("v0.5.0"));
    CHECK(V("v0.5.0") < V("v0.6.0-alpha"));
    CHECK(V("v0.9.9") < V("v0.10.0-alpha"));
    CHECK(V("v0.5-alpha") == V("v0.5.0-alpha"));
    // "alphaview" (alpha preview) sorts after alpha and before beta.
    CHECK(V("v0.5.1-alpha") < V("v0.6.0-alphaview"));
    CHECK(V("v0.6.0-alpha") < V("v0.6.0-alphaview"));
    CHECK(V("v0.6.0-alphaview") < V("v0.6.0-beta"));
    CHECK(!(V("v1.0.0") < V("v1.0.0")));
}

void TestDisplayName() {
    CHECK(V("v0.5.0-alpha").DisplayName() == "0.5 alpha");
    CHECK(V("v1.2.3").DisplayName() == "1.2.3");
    CHECK(V("v1.0.0").DisplayName() == "1.0");
    // The version this build was made as (CMakeLists.txt) reads back the same.
    const AppVersion cur = AppVersion::Current();
    CHECK(AppVersion::Parse("v" + std::to_string(cur.major) + "." + std::to_string(cur.minor) + "." +
                            std::to_string(cur.patch) + (cur.label.empty() ? "" : "-" + cur.label)) == cur);
}

nlohmann::json Release(const char* tag, bool draft = false, const char* asset = "Bibirble.exe") {
    nlohmann::json r = {{"tag_name", tag}, {"draft", draft},
                        {"html_url", std::string("https://example.test/") + tag},
                        {"body", "notes"}, {"assets", nlohmann::json::array()}};
    if (asset) r["assets"].push_back({{"name", asset},
                                      {"browser_download_url", std::string("https://example.test/dl/") + tag}});
    return r;
}

void TestPick() {
    const AppVersion cur = V("v0.5.0-alpha");
    // GitHub lists newest first, but don't rely on it.
    nlohmann::json list = nlohmann::json::array({
        Release("v0.5.0-alpha"), Release("v0.7.0-alpha", true), Release("v0.6.0-alpha"),
        Release("v0.5.1-alpha"), Release("not-a-version"), Release("v0.4.0")});
    auto pick = PickNewestRelease(list, cur, "Bibirble.exe");
    CHECK(pick && pick->tag == "v0.6.0-alpha");  // the draft is skipped
    CHECK(pick && pick->downloadUrl == "https://example.test/dl/v0.6.0-alpha");
    CHECK(pick && pick->pageUrl == "https://example.test/v0.6.0-alpha");

    // No file for this computer: still offered, as a page to open.
    auto noFile = PickNewestRelease(list, cur, "Bibirble-linux-x86_64");
    CHECK(noFile && noFile->tag == "v0.6.0-alpha" && noFile->downloadUrl.empty());

    // Up to date, and odd answers.
    CHECK(!PickNewestRelease(list, V("v0.6.0-alpha"), "Bibirble.exe"));
    CHECK(!PickNewestRelease(nlohmann::json::array(), cur, "Bibirble.exe"));
    CHECK(!PickNewestRelease(nlohmann::json{{"message", "API rate limit exceeded"}}, cur, "Bibirble.exe"));
    CHECK(!PickNewestRelease(nlohmann::json::array({42, "x", nullptr}), cur, "Bibirble.exe"));
}
}  // namespace

int main() {
    TestParse();
    TestOrder();
    TestDisplayName();
    TestPick();
    std::printf("%d checks, %d failures\n", g_checks, g_failures);
    return g_failures == 0 ? 0 : 1;
}
