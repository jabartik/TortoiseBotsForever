// Standalone check for forever/src/TbVersionPure.h:
//   g++ -std=c++20 -O1 -Wall -Wextra -I. forever/tools/test_version_pure.cpp -o /tmp/test_version && /tmp/test_version
#include "forever/src/TbVersionPure.h"

#include <cstdio>

namespace vt = TortoiseBots::versiontext;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    // A build of the release tag says the release alone; any other commit says which one.
    CHECK(vt::VersionText("1.0.0", "0123456789", true, false) == "1.0.0");
    CHECK(vt::VersionText("1.0.0", "0123456789", false, false) == "1.0.0+0123456789");
    CHECK(vt::VersionText("1.0.0", "0123456789", true, true) == "1.0.0+0123456789-modified");
    CHECK(vt::VersionText("1.0.0", "0123456789", false, true) == "1.0.0+0123456789-modified");
    // No commit (a source archive, no git): never the plain number of the release itself.
    CHECK(vt::VersionText("1.0.0", "", false, false) == "1.0.0+unknown");
    CHECK(vt::VersionText("1.0.0", "", true, false) == "1.0.0+unknown");
    CHECK(vt::VersionText("", "", false, false) == "unknown+unknown");
    CHECK(vt::VersionText("", "0123456789", false, false) == "unknown+0123456789");

    CHECK(vt::ReportText("1.0.0", "0123456789", false, "a7675fb9b7c9") == "1.0.0 (commit 0123456789, core a7675fb9b7c9)");
    CHECK(vt::ReportText("1.0.0+0123456789-modified", "0123456789", true, "a7675fb9b7c9+") ==
        "1.0.0+0123456789-modified (commit 0123456789-modified, core a7675fb9b7c9+)");
    CHECK(vt::ReportText("1.0.0+unknown", "", false, "") == "1.0.0+unknown (commit unknown, core unknown)");
    CHECK(vt::ReportText("unknown+unknown", "", false, "unknown") == "unknown+unknown (commit unknown, core unknown)");

    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
