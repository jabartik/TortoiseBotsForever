// Standalone test for the hired companions' bag policy.
//
//   g++ -std=c++17 -Wall -Wextra tools/test_hire_bag_policy.cpp -o /tmp/test_hire_bag_policy

#include "../runtime/policy/hire/HireBagPolicy.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace TortoiseBots::hirebags;
using TortoiseBots::poolbags::Candidate;

static int checks = 0;
#define CHECK(cond) do { \
    ++checks; \
    if (!(cond)) { \
        std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        std::exit(1); \
    } \
} while (0)

static Candidate Plain(std::uint32_t id, std::uint32_t slots, std::uint32_t req = 0,
    std::uint32_t ilvl = 1, std::uint32_t quality = 1)
{
    return Candidate{ id, slots, req, ilvl, quality, 0 };
}

int main()
{
    // Table A: sizes stay 16/18/20 from levels 1/40/60.
    std::vector<HireBagEntry> table;
    CHECK(ParseHireBagTable(kDefaultHireBagTable, table));
    CHECK(table.size() == 3);
    CHECK(table[0].minLevel == 1 && table[0].slots == 16 && table[0].itemId == 4500);
    CHECK(table[1].minLevel == 40 && table[1].slots == 18 && table[1].itemId == 14155);
    CHECK(table[2].minLevel == 60 && table[2].slots == 20 && table[2].itemId == 14156);

    CHECK(HireBagRow(1, table) == &table[0]);
    CHECK(HireBagRow(39, table) == &table[0]);
    CHECK(HireBagRow(40, table) == &table[1]);
    CHECK(HireBagRow(59, table) == &table[1]);
    CHECK(HireBagRow(60, table) == &table[2]);
    CHECK(HireBagRow(0, table) == nullptr);

    // Bad tables: first level 1, ascending levels, sizes 1..20, never falling.
    std::vector<HireBagEntry> bad;
    CHECK(!ParseHireBagTable("", bad));
    CHECK(!ParseHireBagTable("40:18:14155", bad));
    CHECK(!ParseHireBagTable("1:0", bad));
    CHECK(!ParseHireBagTable("1:21", bad));
    CHECK(!ParseHireBagTable("1:16,40:14", bad));
    CHECK(!ParseHireBagTable("1:16,40:16,30:18", bad));
    CHECK(!ParseHireBagTable("1:16,40", bad));
    CHECK(!ParseHireBagTable("1:16,", bad));
    CHECK(!ParseHireBagTable("1:16:abc", bad));
    CHECK(!ParseHireBagTable("1:16:4500:9", bad));
    std::vector<HireBagEntry> plainDegrade;
    CHECK(ParseHireBagTable("1:16,40:16,60:16", plainDegrade));
    CHECK(plainDegrade.size() == 3 && plainDegrade[0].itemId == 0);

    std::vector<Candidate> candidates = {
        Plain(4500, 16, 0, 55, 2),
        Plain(10, 16, 0, 1, 1),
        Plain(14155, 18, 0, 60, 2),
        Plain(14156, 20, 0, 62, 3),
        Plain(20, 20, 0, 1, 1),
        Plain(21, 20, 50, 60, 2),   // level gated
        Plain(99, 14, 0, 1, 1),     // wrong size
    };
    CHECK(PickHireBag(1, table, candidates)->itemId == 4500);
    CHECK(PickHireBag(39, table, candidates)->itemId == 4500);
    CHECK(PickHireBag(40, table, candidates)->itemId == 14155);
    CHECK(PickHireBag(59, table, candidates)->itemId == 14155);
    CHECK(PickHireBag(60, table, candidates)->itemId == 14156);

    // A row id that is missing or wrong-sized falls back to the plainest exact-size bag.
    std::vector<HireBagEntry> fallback;
    CHECK(ParseHireBagTable("1:16:999", fallback));
    CHECK(PickHireBag(1, fallback, candidates)->itemId == 10);   // exact 16, lowest quality
    std::vector<HireBagEntry> noId;
    CHECK(ParseHireBagTable("1:20", noId));
    CHECK(PickHireBag(1, noId, candidates)->itemId == 20);      // exact 20, lowest quality
    // No exact size: null, never a larger bag.
    std::vector<HireBagEntry> eighteen;
    CHECK(ParseHireBagTable("1:18:1234", eighteen));
    CHECK(PickHireBag(1, eighteen, { Plain(30, 16), Plain(31, 20) }) == nullptr);
    CHECK(PickHireBag(1, {}, candidates) == nullptr);

    // Replacement: a given bag only, out of combat, larger target only.
    CHECK(MayReplaceHireBag(true, false, 16, 18));
    CHECK(!MayReplaceHireBag(false, false, 16, 18));   // player-given bag stays
    CHECK(!MayReplaceHireBag(true, true, 16, 18));     // no swap in combat
    CHECK(!MayReplaceHireBag(true, false, 18, 18));
    CHECK(!MayReplaceHireBag(true, false, 20, 18));    // never smaller

    // Creation: only an empty slot and only while no given bag lies unworn.
    CHECK(MayCreateHireBag(true, false));
    CHECK(!MayCreateHireBag(true, true));
    CHECK(!MayCreateHireBag(false, false));

    std::printf("hire bag policy: %d checks passed\n", checks);
    return 0;
}
