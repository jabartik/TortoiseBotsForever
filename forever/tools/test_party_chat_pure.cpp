// Standalone test of the core-free party chat rules: forever/src/host/TbPartyChatPure.h.
//
//   g++ -std=c++17 -O1 -Wall -Wextra -I. -Iforever/src forever/tools/test_party_chat_pure.cpp -o /tmp/test_party_chat_pure && /tmp/test_party_chat_pure

#include "host/TbPartyChatPure.h"

#include <cstdint>
#include <cstdio>
#include <vector>

namespace pure = TortoiseBots::partychat::pure;

static int g_checks = 0;
static int g_fail = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static pure::GroupFacts Party()
{
    pure::GroupFacts g;
    g.hasRealPlayer = true;
    g.raid = false;
    g.members = 5;
    return g;
}

static pure::GroupFacts Raid40()
{
    pure::GroupFacts g;
    g.hasRealPlayer = true;
    g.raid = true;
    g.members = 40;
    return g;
}

static pure::DrinkFacts Healer(bool inCombat = false)
{
    pure::DrinkFacts f;
    f.alive = true;
    f.usesMana = true;
    f.healer = true;
    f.inCombat = inCombat;
    f.manaPct = 20;
    return f;
}

// Only a party with a real player hears anything; a raid over five members hears only the healers' lines.
static void GroupGate()
{
    pure::GroupFacts none;
    none.members = 5;
    for (pure::LineKind k = pure::LineKind::HealerDrink; k < pure::LineKind::Count; k = pure::LineKind(static_cast<int>(k) + 1))
        CHECK(!pure::LineAllowed(none, k));

    pure::GroupFacts party = Party();
    for (pure::LineKind k = pure::LineKind::HealerDrink; k < pure::LineKind::Count; k = pure::LineKind(static_cast<int>(k) + 1))
        CHECK(pure::LineAllowed(party, k));

    pure::GroupFacts raid = Raid40();
    CHECK(pure::LineAllowed(raid, pure::LineKind::HealerDrink));
    CHECK(pure::LineAllowed(raid, pure::LineKind::HealerOutOfMana));
    CHECK(pure::LineAllowed(raid, pure::LineKind::HealerReady));
    CHECK(!pure::LineAllowed(raid, pure::LineKind::OtherManaDrink));
    CHECK(!pure::LineAllowed(raid, pure::LineKind::DeathDown));
    CHECK(!pure::LineAllowed(raid, pure::LineKind::DeathNobody));
    CHECK(!pure::LineAllowed(raid, pure::LineKind::LootQuestItem));

    pure::GroupFacts raid5 = Raid40();
    raid5.members = 5;
    CHECK(pure::LineAllowed(raid5, pure::LineKind::DeathDown));

    // 5 members with 1 tank and 1 healer, and 40 with 4 tanks and 10 healers: the healer line is the raid survivor.
    pure::GroupFacts five = Party();
    five.members = 5;
    CHECK(pure::LineAllowed(five, pure::LineKind::HealerDrink));
    CHECK(pure::LineAllowed(five, pure::LineKind::DeathNobody));
    CHECK(pure::LineAllowed(raid, pure::LineKind::HealerDrink));
    CHECK(!pure::LineAllowed(raid, pure::LineKind::DeathNobody));
}

static void HealerDrinkRule()
{
    pure::GroupFacts g = Party();
    pure::BotLog log;

    pure::DrinkFacts f = Healer();
    f.drinkingNow = true;
    f.manaPct = 29;
    CHECK(pure::DecideDrink(f, g, log, 0) == pure::DrinkVerdict::HealerDrink);
    pure::Stamp(log, pure::LineKind::HealerDrink, 1000);

    f.manaPct = 30;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    f.manaPct = 20;
    f.playerDrinkingBeside = true;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    f.playerDrinkingBeside = false;
    f.wasDrinking = true;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    f.wasDrinking = false;
    CHECK(pure::DecideDrink(f, g, log, 1000 + pure::kBotCooldownMs - 1) == pure::DrinkVerdict::None);
    CHECK(pure::DecideDrink(f, g, log, 1000 + pure::kBotCooldownMs) == pure::DrinkVerdict::HealerDrink);

    pure::GroupFacts noPlayer;
    noPlayer.members = 5;
    CHECK(pure::DecideDrink(f, noPlayer, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    pure::GroupFacts raid = Raid40();
    CHECK(pure::DecideDrink(f, raid, pure::BotLog{}, 0) == pure::DrinkVerdict::HealerDrink);
}

static void HealerCombatOomRule()
{
    pure::GroupFacts g = Party();
    pure::BotLog log;
    pure::DrinkFacts f = Healer(true);
    f.manaPct = 9;
    CHECK(pure::DecideDrink(f, g, log, 0) == pure::DrinkVerdict::HealerOutOfMana);
    pure::Stamp(log, pure::LineKind::HealerOutOfMana, 500);
    CHECK(pure::DecideDrink(f, g, log, 500 + pure::kBotCooldownMs - 1) == pure::DrinkVerdict::None);
    CHECK(pure::DecideDrink(f, g, log, 500 + pure::kBotCooldownMs) == pure::DrinkVerdict::HealerOutOfMana);

    f.manaPct = 10;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    // The cooldown is per bot and kind: a drink line already said does not block the combat line.
    pure::BotLog drinkLog;
    pure::Stamp(drinkLog, pure::LineKind::HealerDrink, 0);
    CHECK(pure::DecideDrink(f, g, drinkLog, 100) == pure::DrinkVerdict::None);
    f.manaPct = 5;
    CHECK(pure::DecideDrink(f, g, drinkLog, 100) == pure::DrinkVerdict::HealerOutOfMana);

    f.healer = false;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);
}

static void OtherManaUserRule()
{
    pure::GroupFacts g = Party();
    pure::DrinkFacts f;
    f.alive = true;
    f.usesMana = true;
    f.healer = false;
    f.drinkingNow = true;
    f.manaPct = 25;
    f.playerFarOrMovingAway = true;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::OtherManaDrink);

    pure::BotLog log;
    pure::Stamp(log, pure::LineKind::OtherManaDrink, 2000);
    CHECK(pure::DecideDrink(f, g, log, 2000 + pure::kBotCooldownMs - 1) == pure::DrinkVerdict::None);
    CHECK(pure::DecideDrink(f, g, log, 2000 + pure::kBotCooldownMs) == pure::DrinkVerdict::OtherManaDrink);

    f.playerFarOrMovingAway = false;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);
    f.playerFarOrMovingAway = true;
    f.inCombat = true;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);
    f.inCombat = false;
    f.playerDrinkingBeside = true;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);
    f.playerDrinkingBeside = false;
    f.manaPct = 30;
    CHECK(pure::DecideDrink(f, g, pure::BotLog{}, 0) == pure::DrinkVerdict::None);

    // A raid over five members does not hear the other mana users.
    pure::GroupFacts raid = Raid40();
    f.manaPct = 20;
    CHECK(pure::DecideDrink(f, raid, pure::BotLog{}, 0) == pure::DrinkVerdict::None);
}

static void ReadyRule()
{
    pure::ReadyState state;
    pure::NoteHealerSpoke(state, 11);
    pure::NoteHealerSpoke(state, 11);
    std::vector<pure::ReadyReading> readings = { { 11, true, 80 } };
    CHECK(pure::ConsumeReady(state, readings) == 0);
    readings[0].manaPct = 81;
    CHECK(pure::ConsumeReady(state, readings) == 11);
    CHECK(pure::ConsumeReady(state, readings) == 0);

    pure::ReadyState two;
    pure::NoteHealerSpoke(two, 21);
    pure::NoteHealerSpoke(two, 22);
    std::vector<pure::ReadyReading> both = { { 21, true, 90 }, { 22, true, 50 } };
    CHECK(pure::ConsumeReady(two, both) == 0);
    both[1].manaPct = 81;
    CHECK(pure::ConsumeReady(two, both) == 22);
    CHECK(pure::ConsumeReady(two, both) == 0);

    pure::ReadyState gone;
    pure::NoteHealerSpoke(gone, 31);
    pure::NoteHealerSpoke(gone, 32);
    std::vector<pure::ReadyReading> mixed = { { 31, false, 0 }, { 32, true, 95 } };
    CHECK(pure::ConsumeReady(gone, mixed) == 32);

    pure::ReadyState empty;
    pure::NoteHealerSpoke(empty, 41);
    std::vector<pure::ReadyReading> absent;
    CHECK(pure::ConsumeReady(empty, absent) == 0);
}

static void DeathRule()
{
    pure::GroupFacts g = Party();
    pure::DeathMember victim;
    victim.guid = 1;
    victim.alive = false;
    victim.sameMap = true;

    pure::DeathMember dpsBot;
    dpsBot.guid = 2;
    dpsBot.bot = true;
    dpsBot.alive = true;
    dpsBot.sameMap = true;
    dpsBot.canRaise = true;

    pure::DeathMember healerBot;
    healerBot.guid = 3;
    healerBot.bot = true;
    healerBot.alive = true;
    healerBot.sameMap = true;
    healerBot.canRaise = true;
    healerBot.healer = true;

    std::vector<pure::DeathMember> members = { victim, dpsBot, healerBot };
    pure::DeathDecision d = pure::DecideDeath(g, members, 1);
    CHECK(d.verdict == pure::DeathVerdict::DownLine);
    CHECK(d.speaker == 3);

    // A raiser on another map or a dead raiser does not count.
    std::vector<pure::DeathMember> far = { victim, dpsBot };
    far[1].sameMap = false;
    pure::DeathMember otherBot;
    otherBot.guid = 4;
    otherBot.bot = true;
    otherBot.alive = true;
    otherBot.sameMap = true;
    far.push_back(otherBot);
    d = pure::DecideDeath(g, far, 1);
    CHECK(d.verdict == pure::DeathVerdict::NobodyLine);
    CHECK(d.speaker == 4);

    // If only a real player can raise, no bot promises a raise and nobody says nobody can.
    std::vector<pure::DeathMember> playerOnly = { victim, otherBot };
    pure::DeathMember player;
    player.guid = 5;
    player.bot = false;
    player.alive = true;
    player.sameMap = true;
    player.canRaise = true;
    playerOnly.push_back(player);
    d = pure::DecideDeath(g, playerOnly, 1);
    CHECK(d.verdict == pure::DeathVerdict::None);

    // A raid over five members does not hear death lines.
    d = pure::DecideDeath(Raid40(), members, 1);
    CHECK(d.verdict == pure::DeathVerdict::None);

    pure::GroupFacts noPlayer;
    noPlayer.members = 5;
    d = pure::DecideDeath(noPlayer, members, 1);
    CHECK(d.verdict == pure::DeathVerdict::None);

    // Once per death: a body stays reported until it is alive again.
    pure::DeathTracker tracker;
    CHECK(tracker.NewDeath(1, false));
    CHECK(!tracker.NewDeath(1, false));
    CHECK(!tracker.NewDeath(1, true));
    CHECK(tracker.NewDeath(1, false));
    CHECK(!tracker.NewDeath(1, false));
}

static void LootRule()
{
    pure::LootFacts facts;
    facts.group = Party();
    facts.itemStartsOrServesQuestOrKey = true;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::LeaveForPlayer);
    CHECK(pure::DecideQuestLoot(facts, false) == pure::LootVerdict::TakeAndTell);

    facts.itemStartsOrServesQuestOrKey = false;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeSilently);

    facts.itemStartsOrServesQuestOrKey = true;
    pure::GroupFacts none;
    none.members = 5;
    facts.group = none;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeSilently);

    facts.group = Raid40();
    CHECK(pure::DecideQuestLoot(facts, false) == pure::LootVerdict::TakeSilently);

    // H1, H3 and M3: an explicit order, a free-for-all copy or a won roll always takes.
    facts.group = Party();
    facts.explicitOrder = true;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeSilently);
    facts.explicitOrder = false;
    facts.personalCopy = true;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeSilently);
    facts.personalCopy = false;
    facts.wonItem = true;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeSilently);
    facts.wonItem = false;

    // A left item is taken after its 60 s leave window, even while the player could still take it.
    facts.leftForPlayerExpired = true;
    CHECK(pure::DecideQuestLoot(facts, true) == pure::LootVerdict::TakeAndTell);
    facts.leftForPlayerExpired = false;
}

static void HandoutRule()
{
    CHECK(pure::HandoutLineDue(-1, 0));
    CHECK(!pure::HandoutLineDue(1000, 1000 + pure::kHandoutRepeatSec - 1));
    CHECK(pure::HandoutLineDue(1000, 1000 + pure::kHandoutRepeatSec));
    CHECK(!pure::RepeatLineDue(1000, 1059, 60));
    CHECK(pure::RepeatLineDue(1000, 1060, 60));

    CHECK(pure::LootLineDue(-1, 0));
    CHECK(!pure::LootLineDue(1000, 1000 + pure::kLootLineRepeatSec - 1));
    CHECK(pure::LootLineDue(1000, 1000 + pure::kLootLineRepeatSec));

    CHECK(pure::LeftForPlayerActive(1000, 1059));
    CHECK(!pure::LeftForPlayerActive(1000, 1060));
    CHECK(!pure::LeftForPlayerDue(1000, 1059));
    CHECK(pure::LeftForPlayerDue(1000, 1060));
}

static void RaiseClassRule()
{
    CHECK(pure::RaiseSpellForClass(pure::kClassPriest) == std::string("resurrection"));
    CHECK(pure::RaiseSpellForClass(pure::kClassPaladin) == std::string("redemption"));
    CHECK(pure::RaiseSpellForClass(pure::kClassShaman) == std::string("ancestral spirit"));
    CHECK(pure::RaiseSpellForClass(pure::kClassDruid) == std::string("revive"));
    CHECK(pure::RaiseSpellForClass(1) == nullptr); // warrior
    CHECK(pure::RaiseSpellForClass(0) == nullptr);
}

// One limit for all healers of a party or raid: a kind of line said by one healer is not said again by another one
// within the single-bot window; the kinds do not block each other; the same healer is bound only by his own window.
static void SharedHealerLimit()
{
    // 40 members with 10 healers, all sitting down to drink in the same tick: one line.
    pure::GroupLog raid;
    pure::GroupFacts const facts = Raid40();
    int said = 0;
    for (std::uint64_t healer = 1; healer <= 10; ++healer)
    {
        pure::BotLog own;
        pure::DrinkFacts f = Healer();
        f.drinkingNow = true;
        if (pure::DecideDrink(f, facts, own, 1000) != pure::DrinkVerdict::HealerDrink)
            continue;
        if (!pure::GroupLineFree(raid, pure::LineKind::HealerDrink, healer, 1000))
            continue;
        pure::NoteGroupLine(raid, pure::LineKind::HealerDrink, healer, 1000);
        ++said;
    }
    CHECK(said == 1);
    CHECK(!pure::GroupLineFree(raid, pure::LineKind::HealerDrink, 2, 1000 + pure::kBotCooldownMs - 1));
    CHECK(pure::GroupLineFree(raid, pure::LineKind::HealerDrink, 2, 1000 + pure::kBotCooldownMs));
    CHECK(pure::GroupLineFree(raid, pure::LineKind::HealerOutOfMana, 2, 2000));
    CHECK(pure::GroupLineFree(raid, pure::LineKind::HealerReady, 2, 2000));
    // The same healer is not held by the shared limit (his own window is BotLog's).
    CHECK(pure::GroupLineFree(raid, pure::LineKind::HealerDrink, 1, 2000));
    // The other lines have their own rules.
    pure::NoteGroupLine(raid, pure::LineKind::DeathDown, 1, 1000);
    CHECK(pure::GroupLineFree(raid, pure::LineKind::DeathDown, 2, 1000));

    // A held "Ready." is kept, not lost: it is said when the window of the other healer's line ends.
    pure::GroupLog said5;
    pure::NoteGroupLine(said5, pure::LineKind::HealerReady, 51, 5000);
    pure::ReadyState state;
    pure::NoteHealerSpoke(state, 52);
    std::vector<pure::ReadyReading> const full = { { 52, true, 95 } };
    CHECK(pure::ConsumeReady(state, full, said5, 6000) == 0);
    CHECK(state.spoken.size() == 1);
    CHECK(pure::ConsumeReady(state, full, said5, 5000 + pure::kBotCooldownMs) == 52);
    CHECK(state.spoken.empty());

    // Five members, one healer: his second "Ready." inside 60 s is said as before.
    pure::GroupLog one;
    pure::NoteGroupLine(one, pure::LineKind::HealerReady, 61, 5000);
    pure::ReadyState again;
    pure::NoteHealerSpoke(again, 61);
    std::vector<pure::ReadyReading> const own = { { 61, true, 95 } };
    CHECK(pure::ConsumeReady(again, own, one, 6000) == 61);
}

struct RaidHealer
{
    std::uint64_t guid;
    std::uint8_t mana;
};

// One world tick over the healers as the host runs it: asked in OrderByNeed's order, the shared limit after each line.
static std::vector<std::uint64_t> HealerTick(pure::GroupFacts const& facts, std::vector<RaidHealer> healers,
    bool inCombat, pure::GroupLog& said, std::int64_t now)
{
    pure::OrderByNeed(healers, facts, [](RaidHealer const& healer) { return healer.mana; });
    std::vector<std::uint64_t> speakers;
    for (RaidHealer const& healer : healers)
    {
        pure::BotLog own;
        pure::DrinkFacts f = Healer(inCombat);
        f.drinkingNow = !inCombat;
        f.manaPct = healer.mana;
        pure::DrinkVerdict const verdict = pure::DecideDrink(f, facts, own, now);
        if (verdict == pure::DrinkVerdict::None)
            continue;
        pure::LineKind const kind = pure::VerbalKind(verdict);
        if (!pure::GroupLineFree(said, kind, healer.guid, now))
            continue;
        pure::NoteGroupLine(said, kind, healer.guid, now);
        speakers.push_back(healer.guid);
    }
    return speakers;
}

static void NeediestHealerSpeaks()
{
    pure::GroupFacts party = Party();
    pure::GroupFacts const raid = Raid40();
    struct Row
    {
        char const* name;
        pure::GroupFacts facts;
        bool inCombat;
        std::vector<RaidHealer> healers; // member order
        std::uint64_t speaker;
    };
    std::vector<Row> const rows = {
        { "raid of 40, 8 healers out of mana in a fight", raid, true,
            { {1, 9}, {2, 8}, {3, 7}, {4, 6}, {5, 1}, {6, 5}, {7, 4}, {8, 3} }, 5 },
        { "raid of 40, 8 healers sitting down to drink", raid, false,
            { {1, 29}, {2, 25}, {3, 20}, {4, 15}, {5, 28}, {6, 22}, {7, 18}, {8, 4} }, 8 },
        { "raid: equal mana keeps the member order", raid, true,
            { {1, 9}, {2, 3}, {3, 3}, {4, 9}, {5, 9}, {6, 9}, {7, 9}, {8, 9} }, 2 },
        { "raid: a healer who has enough mana is not asked to speak", raid, true,
            { {1, 90}, {2, 80}, {3, 70}, {4, 60}, {5, 50}, {6, 40}, {7, 9}, {8, 30} }, 7 },
        { "party of five: the first in member order, as before", party, true, { {1, 9}, {2, 1} }, 1 },
    };
    for (Row const& row : rows)
    {
        pure::GroupLog said;
        std::vector<std::uint64_t> const speakers = HealerTick(row.facts, row.healers, row.inCombat, said, 1000);
        bool const ok = speakers.size() == 1 && speakers.front() == row.speaker;
        if (!ok)
            std::printf("row failed: %s (speaker %llu)\n", row.name,
                static_cast<unsigned long long>(speakers.empty() ? 0 : speakers.front()));
        CHECK(ok);
    }
}

int main()
{
    GroupGate();
    HealerDrinkRule();
    HealerCombatOomRule();
    OtherManaUserRule();
    ReadyRule();
    DeathRule();
    LootRule();
    HandoutRule();
    RaiseClassRule();
    SharedHealerLimit();
    NeediestHealerSpeaks();

    if (g_fail)
    {
        std::printf("test_party_chat_pure: %d checks, %d failed\n", g_checks, g_fail);
        return 1;
    }
    std::printf("test_party_chat_pure: %d checks passed\n", g_checks);
    return 0;
}
