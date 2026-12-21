// Standalone regression test for the isolated start zone reload (AiPlayerbot.IsolatedStartZones):
// ai/playerbot/policy/travel/IsolatedStartZonesPolicy.h. A `.reload config` after a good boot must
// rebuild the configured set (empty -> populated -> empty), and a failed read keeps the loaded set.

#include "../ai/playerbot/policy/travel/IsolatedStartZonesPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unordered_set>
#include <vector>

using namespace ai::isolated_start_zones;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

int main()
{
    // The setting's parser: comma-separated positive 32-bit ids, spaces and tabs trimmed, blanks skipped,
    // every malformed token reported instead of silently becoming 0.
    ParseResult const parsed = ParseIsolatedStartZones(" 14 , 215, , abc, -3, 0, 4294967296, +7");
    CHECK((parsed.zones == std::unordered_set<std::uint32_t>{ 14, 215, 7 }));
    CHECK((parsed.invalid == std::vector<std::string>{ " abc", " -3", " 0", " 4294967296" }));

    // Empty -> populated -> empty, the reload sequence after a successful boot.
    std::unordered_set<std::uint32_t> zones;
    std::vector<std::string> invalid;
    CHECK(ApplyIsolatedStartZonesReload(true, "", zones, invalid));
    CHECK(zones.empty());
    CHECK(invalid.empty());
    CHECK(ApplyIsolatedStartZonesReload(true, "14, 215", zones, invalid));
    CHECK((zones == std::unordered_set<std::uint32_t>{ 14, 215 }));
    CHECK(invalid.empty());
    CHECK(ApplyIsolatedStartZonesReload(true, "", zones, invalid));
    CHECK(zones.empty());

    // A failed read (unreadable or malformed ini file) keeps the loaded list instead of clearing it.
    CHECK(ApplyIsolatedStartZonesReload(true, "14", zones, invalid));
    CHECK(!ApplyIsolatedStartZonesReload(false, "", zones, invalid));
    CHECK((zones == std::unordered_set<std::uint32_t>{ 14 }));

    std::printf("PASS test_isolated_start_zones_policy: %d checks\n", checks);
    return 0;
}
