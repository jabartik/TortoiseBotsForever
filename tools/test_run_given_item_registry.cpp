// Standalone check for runtime/RunGivenItemRegistry.h: the only record of the items a run handed its bots, by item
// guid. The run's glue (forever/src/host/run/TbRunGiveItems.cpp) and the bot item paths (GiveItemAction, SellAction,
// the vendor sale) use it.
//   g++ -std=c++17 -Wall -Wextra tools/test_run_given_item_registry.cpp -o /tmp/t && /tmp/t
#include "../runtime/RunGivenItemRegistry.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace TortoiseBots;
using RunGivenItems::Kind;

static Kind const& kindAmmo() { static Kind const kind = Kind::Ammo; return kind; }

static bool Marked(std::uint64_t item) { return RunGivenItems::All().at(item).takeBack; }

// A given instance is known by its own GUID only: another instance of the same entry (the bot's own copy) is not.
static void TestRegistryKnowsTheGivenInstanceOnly()
{
    RunGivenItems::Add(5001, 1, 7, Kind::Needed);
    CHECK(RunGivenItems::Has(5001));
    CHECK(!RunGivenItems::Has(5002)); // the bot's own copy of the same key
    CHECK(!RunGivenItems::Has(0));
    RunGivenItems::Add(0, 1, 7, Kind::Needed);
    CHECK(!RunGivenItems::Has(0));
    RunGivenItems::Remove(5001);
    CHECK(!RunGivenItems::Has(5001));

    // M3: an existing entry keeps its kind and its take-back; a later give of another kind never overwrites it.
    RunGivenItems::Add(5010, 1, 0, Kind::Ammo);
    RunGivenItems::TakeBack(0, 1, &kindAmmo());
    CHECK(Marked(5010));
    CHECK(!RunGivenItems::Add(5010, 1, 0, Kind::CheatAmmo));
    CHECK(RunGivenItems::All().at(5010).kind == Kind::Ammo && Marked(5010));
    CHECK(RunGivenItems::GuidsOfBot(1).count(5010) == 1);
    RunGivenItems::Remove(5010);
    CHECK(RunGivenItems::GuidsOfBot(1).count(5010) == 0);
}

static void TestTakeBackMarksByRunBotAndKind()
{
    RunGivenItems::Clear();
    RunGivenItems::Add(10, 1, 7, Kind::Needed);
    RunGivenItems::Add(11, 1, 7, Kind::Potion);
    RunGivenItems::Add(12, 2, 7, Kind::Potion);
    RunGivenItems::Add(13, 2, 8, Kind::Needed);
    CHECK(RunGivenItems::Holders(7, Kind::Needed) == std::vector<std::uint64_t>{ 1 });
    CHECK(RunGivenItems::Holders(7, Kind::Potion).size() == 2);
    Kind const potion = Kind::Potion;
    RunGivenItems::TakeBack(7, 1, &potion);
    CHECK(Marked(11) && !Marked(10) && !Marked(12) && !Marked(13));
    CHECK(RunGivenItems::Has(11)); // still the run's until the sweep has taken it
    CHECK(RunGivenItems::Holders(7, Kind::Potion) == std::vector<std::uint64_t>{ 2 });
    RunGivenItems::TakeBack(7);
    CHECK(Marked(10) && Marked(12) && !Marked(13));
    CHECK(RunGivenItems::Holders(7, Kind::Needed).empty());
}

static void TestALoginForgetsThatCharacterOnly()
{
    RunGivenItems::Clear();
    RunGivenItems::Add(10, 1, 7, Kind::Needed);
    RunGivenItems::Add(11, 2, 7, Kind::Needed);
    RunGivenItems::ForgetBot(1);
    CHECK(!RunGivenItems::Has(10) && RunGivenItems::Has(11));
}

// The free food and water carry the mark, but no run owns them and they are never barred from their own bot.
static void TestARationIsMarkedButNobodysLoan()
{
    RunGivenItems::Clear();
    RunGivenItems::Add(20, 1, 0, Kind::Ration);
    RunGivenItems::Add(21, 1, 7, Kind::Potion);
    CHECK(RunGivenItems::Has(20) && RunGivenItems::IsRation(20));
    CHECK(!RunGivenItems::IsRation(21) && !RunGivenItems::IsRation(22));
    CHECK(RunGivenItems::Bots(0).empty() && RunGivenItems::Holders(7, Kind::Potion).size() == 1);
    RunGivenItems::TakeBack(7);
    CHECK(!Marked(20) && Marked(21));
    RunGivenItems::LoanLive() = [](std::uint32_t, std::uint64_t) { return false; };
    CHECK(!RunGivenItems::Barred(20, 1));
    CHECK(RunGivenItems::Barred(20, 2));
    RunGivenItems::LoanLive() = nullptr;
}

int main()
{
    TestARationIsMarkedButNobodysLoan();
    TestRegistryKnowsTheGivenInstanceOnly();
    TestTakeBackMarksByRunBotAndKind();
    TestALoginForgetsThatCharacterOnly();
    std::cout << "ok\n";
    return 0;
}
