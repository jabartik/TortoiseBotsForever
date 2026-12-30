// Standalone test of the junk-at-rests policy (ai/playerbot/policy/loot/RunRestJunkPolicy.h, TortoiseBots.Run.JunkAtRests, #1265):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_run_rest_junk_policy.cpp -o /tmp/test_run_rest_junk_policy && /tmp/test_run_rest_junk_policy
#include "ai/playerbot/policy/loot/RunRestJunkPolicy.h"
#include "runtime/PlayerGivenItemRegistry.h"

#include <cstdio>
#include <utility>
#include <vector>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// A grey stack the policy may throw out: vendor usage, nothing protecting it.
static ai::RestJunkCandidate Grey(std::uint32_t item, std::uint32_t sellValue)
{
    ai::RestJunkCandidate c;
    c.base.itemId = item;
    c.base.quality = 0;
    c.base.stackSellValue = sellValue;
    c.base.usage = 12;          // ITEM_USAGE_VENDOR
    c.base.bagFitsWonItem = true;
    return c;
}

static bool Eligible(ai::RestJunkCandidate const& c, std::vector<std::uint32_t> const& needed = {})
{
    return ai::IsRestJunkEligible(c, needed.data(), needed.size());
}

static void TestGreyIsEligible()
{
    CHECK(Eligible(Grey(1, 5)));
    CHECK(Eligible(Grey(1, 0)));
}

static void TestNeverCases()
{
    // anything of common quality or better
    for (std::uint32_t quality = 1; quality <= 5; ++quality)
    {
        ai::RestJunkCandidate c = Grey(2, 5);
        c.base.quality = quality;
        CHECK(!Eligible(c));
    }
    // a white stack that is plain vendor trash for the run start's sweep still stays at a rest
    ai::RestJunkCandidate whiteTrash = Grey(2, 1);
    whiteTrash.base.quality = 1;
    whiteTrash.base.isNonTrashWhite = false;
    whiteTrash.base.isEquippable = false;
    CHECK(!Eligible(whiteTrash));

    // an item the plan needs from this step on
    CHECK(!Eligible(Grey(3, 5), { 3 }));
    CHECK(!Eligible(Grey(3, 5), { 1, 2, 3 }));
    CHECK(Eligible(Grey(3, 5), { 1, 2, 4 }));

    // quest items
    ai::RestJunkCandidate quest = Grey(4, 5);
    quest.base.isQuestItem = true;
    CHECK(!Eligible(quest));

    // conjured food and water in use
    ai::RestJunkCandidate conjured = Grey(5, 5);
    conjured.extra.conjured = true;
    CHECK(!Eligible(conjured));

    // ammunition
    ai::RestJunkCandidate ammo = Grey(6, 5);
    ammo.base.isAmmo = true;
    CHECK(!Eligible(ammo));

    // keys (item class key or the keyring family)
    ai::RestJunkCandidate key = Grey(7, 5);
    key.base.isKey = true;
    CHECK(!Eligible(key));

    // anything a player or the run gave: the run's instance, a pinned item, a soulbound one
    ai::RestJunkCandidate given = Grey(8, 5);
    given.extra.runGiven = true;
    CHECK(!Eligible(given));
    ai::RestJunkCandidate pinned = Grey(9, 5);
    pinned.base.hasForceUsage = true;
    CHECK(!Eligible(pinned));
    ai::RestJunkCandidate bound = Grey(10, 5);
    bound.base.isSoulbound = true;
    CHECK(!Eligible(bound));

    ai::RestJunkCandidate traded = Grey(8, 5);
    traded.extra.playerGiven = true;       // traded or mailed to the bot by a player
    CHECK(!Eligible(traded));

    // worn pieces, items in an open trade, bags, the hearthstone, the core's no-destroy flag
    ai::RestJunkCandidate worn = Grey(11, 5);
    worn.extra.equipped = true;
    CHECK(!Eligible(worn));
    ai::RestJunkCandidate trading = Grey(12, 5);
    trading.extra.inTrade = true;
    CHECK(!Eligible(trading));
    ai::RestJunkCandidate bag = Grey(13, 5);
    bag.base.isBag = true;
    CHECK(!Eligible(bag));
    ai::RestJunkCandidate stone = Grey(14, 5);
    stone.base.isHearthstone = true;
    CHECK(!Eligible(stone));
    ai::RestJunkCandidate protectedByCore = Grey(15, 5);
    protectedByCore.base.isNoUserDestroy = true;
    CHECK(!Eligible(protectedByCore));

    // a stack a spell or the profession uses, or a guild order consumes
    ai::RestJunkCandidate reagent = Grey(16, 5);
    reagent.base.isReagentOrConsumableUsed = true;
    CHECK(!Eligible(reagent));
    ai::RestJunkCandidate tool = Grey(17, 5);
    tool.base.isProfessionTool = true;
    CHECK(!Eligible(tool));
    ai::RestJunkCandidate order = Grey(18, 5);
    order.base.isGuildOrderStock = true;
    CHECK(!Eligible(order));

    // a usage the bot still wants (keep, equip, use, skill) is no junk
    ai::RestJunkCandidate kept = Grey(19, 5);
    kept.base.usage = 2;
    CHECK(!Eligible(kept));
}

static void TestFloorAndOrder()
{
    CHECK(ai::kRestJunkFreeSlotsFloor == 8);
    CHECK(ai::RestJunkSlotsToFree(0) == 8);
    CHECK(ai::RestJunkSlotsToFree(7) == 1);
    CHECK(ai::RestJunkSlotsToFree(8) == 0);
    CHECK(ai::RestJunkSlotsToFree(30) == 0);

    std::vector<ai::RestJunkCandidate> bags = {
        Grey(1, 50), Grey(2, 5), Grey(3, 30), Grey(4, 1), Grey(5, 20),
    };
    // 5 free: three slots to free, the three cheapest stacks go, cheapest first
    std::vector<std::size_t> plan = ai::PlanRestJunk(bags, 5, {});
    CHECK(plan.size() == 3);
    CHECK(plan.size() == 3 && plan[0] == 3 && plan[1] == 1 && plan[2] == 4);
    // stops at the floor: with 7 free, one stack only
    plan = ai::PlanRestJunk(bags, 7, {});
    CHECK(plan.size() == 1 && plan[0] == 3);
    // at the floor and above: nothing
    CHECK(ai::PlanRestJunk(bags, 8, {}).empty());
    CHECK(ai::PlanRestJunk(bags, 20, {}).empty());
    // less junk than the shortfall: all the junk, no more
    std::vector<ai::RestJunkCandidate> little = { Grey(1, 9), Grey(2, 3) };
    plan = ai::PlanRestJunk(little, 0, {});
    CHECK(plan.size() == 2 && plan[0] == 1 && plan[1] == 0);
    // no candidates
    CHECK(ai::PlanRestJunk({}, 0, {}).empty());
}

static void TestPlanSkipsWhatItMustKeep()
{
    ai::RestJunkCandidate whiteCheap = Grey(1, 1);
    whiteCheap.base.quality = 1;
    ai::RestJunkCandidate conjured = Grey(2, 2);
    conjured.extra.conjured = true;
    ai::RestJunkCandidate needed = Grey(3, 3);
    std::vector<ai::RestJunkCandidate> bags = { whiteCheap, conjured, needed, Grey(4, 40), Grey(5, 50) };
    std::vector<std::size_t> plan = ai::PlanRestJunk(bags, 0, { 3 });
    // only the two plain grey stacks go, though the shortfall is 8
    CHECK(plan.size() == 2 && plan[0] == 3 && plan[1] == 4);
}

static void TestRunGate()
{
    ai::RestJunkRunFacts f;
    f.keyOn = true;
    f.running = true;
    f.restPhase = true;
    CHECK(ai::RestJunkMayRun(f));

    ai::RestJunkRunFacts off = f;
    off.keyOn = false;                      // key off: nothing
    CHECK(!ai::RestJunkMayRun(off));
    ai::RestJunkRunFacts paused = f;
    paused.running = false;
    CHECK(!ai::RestJunkMayRun(paused));
    ai::RestJunkRunFacts walking = f;
    walking.restPhase = false;
    CHECK(!ai::RestJunkMayRun(walking));
    ai::RestJunkRunFacts fighting = f;
    fighting.anyInCombat = true;           // somebody in combat: not at this rest tick
    CHECK(!ai::RestJunkMayRun(fighting));
    ai::RestJunkRunFacts done = f;
    done.doneThisRest = true;              // at most one clean-up per rest
    CHECK(!ai::RestJunkMayRun(done));
    ai::RestJunkRunFacts led = f;
    led.playerLed = true;
    CHECK(!ai::RestJunkMayRun(led));
    ai::RestJunkRunFacts bound = f;
    bound.playerBound = true;
    CHECK(!ai::RestJunkMayRun(bound));
}

// A bound member handed to a player with `.tb master` during the run, then the next rest.
static void TestHandedOverMidRun()
{
    ai::RestJunkBotFacts b;
    b.hostBot = true;
    b.alive = true;
    b.testOrPoolAccount = true;
    auto cleaned = [&b](ai::RestJunkHolders const& holders)
    {
        b.playersBot = ai::RestJunkPlayersBot(holders);
        return ai::RestJunkBotMayBeCleaned(b);
    };
    ai::RestJunkHolders holders;                    // the server's own at the first rest
    CHECK(cleaned(holders));
    holders.commander = true;                       // handed over mid-run
    CHECK(!cleaned(holders));
    holders = {};
    holders.master = true;                          // the host master alone names a player
    CHECK(!cleaned(holders));
    holders = {};
    holders.beforeRun = true;
    CHECK(!cleaned(holders));
    holders = {};
    CHECK(cleaned(holders));                        // handed back: asked again at every rest
}

// A player's grey stack loses its own GUID in a merge (bank and back) and a split makes a second one: the next rest keeps them.
static void TestGivenStackKeepsItsNoteThroughBankAndSplit()
{
    using TortoiseBots::PlayerGivenItems::Add;
    using TortoiseBots::PlayerGivenItems::Has;
    std::uint32_t const bot = 7, otherBot = 8, gift = 100, ownJunk = 200;
    auto rest = [](std::uint32_t who, std::vector<std::pair<std::uint32_t, std::uint32_t>> const& stacks)   // entry, item GUID
    {
        std::vector<ai::RestJunkCandidate> bags;
        for (auto const& stack : stacks)
        {
            ai::RestJunkCandidate c = Grey(stack.first, 5);
            c.extra.playerGiven = Has(who, stack.first, stack.second);
            bags.push_back(c);
        }
        std::vector<std::uint32_t> thrown;
        for (std::size_t i : ai::PlanRestJunk(bags, 0, {}))
            thrown.push_back(stacks[i].second);
        return thrown;
    };
    Add(bot, gift, 500);                                        // the trade or the mail
    CHECK(rest(bot, {{gift, 500}}).empty());
    // banked into a partial stack (GUID 900) and withdrawn: the gift's own GUID is gone
    CHECK(rest(bot, {{gift, 900}}).empty());
    // split in two: the new half has a GUID nobody noted
    CHECK(rest(bot, {{gift, 900}, {gift, 901}}).empty());
    // other junk of the bot still goes, and so does that entry on a bot no player gave it to
    CHECK(rest(bot, {{ownJunk, 600}, {gift, 901}}) == std::vector<std::uint32_t>{600});
    CHECK(rest(otherBot, {{gift, 902}}) == std::vector<std::uint32_t>{902});
    // the noted instance stays kept wherever it goes
    CHECK(rest(otherBot, {{gift, 500}}).empty());
}

static void TestBotGate()
{
    ai::RestJunkBotFacts b;
    b.hostBot = true;
    b.alive = true;
    b.testOrPoolAccount = true;
    CHECK(ai::RestJunkBotMayBeCleaned(b));

    ai::RestJunkBotFacts hired = b;
    hired.hired = true;                    // a hired bot is untouched
    CHECK(!ai::RestJunkBotMayBeCleaned(hired));
    ai::RestJunkBotFacts player = b;
    player.hostBot = false;                // a real player's own character
    CHECK(!ai::RestJunkBotMayBeCleaned(player));
    ai::RestJunkBotFacts playerAlt = b;
    playerAlt.testOrPoolAccount = false;   // a player's own bot on his account
    CHECK(!ai::RestJunkBotMayBeCleaned(playerAlt));
    ai::RestJunkBotFacts claimed = b;
    claimed.claimed = true;                // a guild bot a player claimed sits on a pool account
    CHECK(!ai::RestJunkBotMayBeCleaned(claimed));
    ai::RestJunkBotFacts mastered = b;
    mastered.playersBot = true;            // a player was its master before the run bound it
    CHECK(!ai::RestJunkBotMayBeCleaned(mastered));
    ai::RestJunkBotFacts alt = b;
    alt.autonomous = true;
    CHECK(!ai::RestJunkBotMayBeCleaned(alt));
    ai::RestJunkBotFacts dead = b;
    dead.alive = false;
    CHECK(!ai::RestJunkBotMayBeCleaned(dead));
}

int main()
{
    TestGreyIsEligible();
    TestNeverCases();
    TestFloorAndOrder();
    TestPlanSkipsWhatItMustKeep();
    TestRunGate();
    TestBotGate();
    TestHandedOverMidRun();
    TestGivenStackKeepsItsNoteThroughBankAndSplit();
    std::printf("run rest junk policy: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
