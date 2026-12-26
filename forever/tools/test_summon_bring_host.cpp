// Bring-dead `.bot summon` through the real PlayerConvenience decisions, against a fake world (run by
// test_summon_bring_host.py): a refused destination raises nothing and leaves the corpse and revive wait untouched;
// a ready destination raises the ghost once and lands it on the prepared spot.
#include "behavior/PlayerConvenience.h"
#include "Player.h"

#include <cstdint>
#include <cstdio>
#include <limits>
#include <string>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

using TortoiseBots::PlayerConvenience;
using TortoiseBots::SummonConditions;

namespace
{
struct BringOutcome
{
    bool refused = false;
    std::string code;
    std::string text;
    bool raised = false;
    bool started = false;
    PlayerConvenience::PreparedSpot spot;
};

// The handler's bring-dead sequence: ask the refusal probe first; only when it allows the summon does the ghost get
// raised, its corpse cleared, the revive wait stamped, and the summon start from the prepared spot.
BringOutcome BringDead(Player* player, Player* bot, std::uint64_t nowMs, std::uint64_t& reviveWait)
{
    BringOutcome out;
    std::string code, text;
    PlayerConvenience& service = PlayerConvenience::Instance();
    if (service.RequestRefused(player, bot, nullptr, /*requireMaster*/ false, /*allowDeadDestination*/ false,
            /*botWillBeRaised*/ true, out.spot, code, text))
    {
        out.refused = true;
        out.code = code;
        out.text = text;
        return out;
    }
    bot->ResurrectPlayer(1.0f, false);
    out.raised = true;
    bot->SpawnCorpseBones();
    bot->corpsePresent = false;
    reviveWait = nowMs;

    SummonConditions conditions;
    conditions.revive = false;   // the handler already raised the ghost
    PlayerConvenience::SummonOutcome const outcome =
        service.RequestGroupSummon(player, bot, conditions, /*requireMaster*/ false, /*joinDestParty*/ true, &out.spot);
    out.started = outcome.started;
    out.code = outcome.code;
    out.text = outcome.text;
    return out;
}
}

int main()
{
    WorldSession session;
    Player player(100, &session, "Alice");
    player.mapId = 530;
    player.posX = 10.0f;
    player.posY = 20.0f;
    player.posZ = 3.0f;
    player.orientation = 0.5f;
    player.groundZ = 3.0f;
    Player bot(7, &session, "Bot");
    Player botAboard(8, &session, "BotAboard");
    Player botNoSpot(9, &session, "BotNoSpot");
    Player botFallback(10, &session, "BotFallback");

    // A ready destination: the probe hands back its landing spot, the ghost is raised once, and the summon starts on
    // that exact spot.
    {
        fake::players.clear();
        fake::teleports.clear();
        fake::players[player.guid.counter] = &player;
        fake::players[bot.guid.counter] = &bot;
        player.onTransport = false;
        player.losOk = true;
        player.groundFound = true;
        bot.alive = false;
        bot.corpsePresent = true;
        std::uint64_t reviveWait = 0;

        BringOutcome const out = BringDead(&player, &bot, 5000, reviveWait);
        CHECK(!out.refused);
        CHECK(out.code.empty() && out.text.empty());
        CHECK(out.raised && bot.resurrections == 1 && bot.corpseBones == 1);
        CHECK(!bot.corpsePresent && bot.alive);
        CHECK(reviveWait == 5000);
        CHECK(out.started);
        CHECK(out.spot.origin == &player);
        CHECK(fake::teleports.size() == 1);
        if (fake::teleports.size() == 1)
        {
            FakeTeleport const& teleport = fake::teleports.back();
            CHECK(teleport.bot == &bot && teleport.origin == &player);
            CHECK(teleport.hasLanding && teleport.mapId == player.mapId);
            CHECK(teleport.x == out.spot.x && teleport.y == out.spot.y && teleport.z == out.spot.z);
            CHECK(teleport.joinDestParty);
        }
    }

    // A refused destination (the summon point rides a platform): refusal with text, ghost not raised, corpse and
    // revive wait untouched.
    {
        fake::players.clear();
        fake::teleports.clear();
        fake::players[player.guid.counter] = &player;
        fake::players[botAboard.guid.counter] = &botAboard;
        player.onTransport = true;
        player.losOk = true;
        player.groundFound = true;
        botAboard.alive = false;
        botAboard.corpsePresent = true;
        std::uint64_t reviveWait = 555;

        BringOutcome const out = BringDead(&player, &botAboard, 9000, reviveWait);
        CHECK(out.refused);
        CHECK(!out.code.empty() && !out.text.empty());
        CHECK(out.code == "master-aboard");
        CHECK(!out.raised && botAboard.resurrections == 0 && botAboard.corpseBones == 0);
        CHECK(botAboard.corpsePresent && !botAboard.alive);
        CHECK(reviveWait == 555);
        CHECK(fake::teleports.empty());
        CHECK(out.spot.origin == nullptr);
    }

    // With no room beside the player, the ghost is raised and brought to the player's own spot.
    {
        fake::players.clear();
        fake::teleports.clear();
        fake::players[player.guid.counter] = &player;
        fake::players[botFallback.guid.counter] = &botFallback;
        player.onTransport = false;
        player.losOk = false;
        player.groundFound = false;
        botFallback.alive = false;
        botFallback.corpsePresent = true;
        std::uint64_t reviveWait = 0;

        BringOutcome const out = BringDead(&player, &botFallback, 10000, reviveWait);
        CHECK(!out.refused && out.started);
        CHECK(out.code.empty() && out.text.empty());
        CHECK(out.raised && botFallback.resurrections == 1 && botFallback.corpseBones == 1);
        CHECK(!botFallback.corpsePresent && botFallback.alive);
        CHECK(reviveWait == 10000);
        CHECK(out.spot.origin == &player);
        CHECK(fake::teleports.size() == 1);
        if (fake::teleports.size() == 1)
        {
            FakeTeleport const& teleport = fake::teleports.back();
            CHECK(teleport.bot == &botFallback && teleport.origin == &player);
            CHECK(teleport.hasLanding && teleport.mapId == player.mapId);
            CHECK(teleport.x == player.posX && teleport.y == player.posY && teleport.z == player.posZ);
        }
    }

    // The player's own position is invalid, so the ghost stays untouched.
    {
        fake::players.clear();
        fake::teleports.clear();
        fake::players[player.guid.counter] = &player;
        fake::players[botNoSpot.guid.counter] = &botNoSpot;
        player.posZ = std::numeric_limits<float>::quiet_NaN();
        botNoSpot.alive = false;
        botNoSpot.corpsePresent = true;
        std::uint64_t reviveWait = 777;

        BringOutcome const out = BringDead(&player, &botNoSpot, 10000, reviveWait);
        CHECK(out.refused && !out.started);
        CHECK(out.code == "no-spot");
        CHECK(!out.code.empty() && !out.text.empty());
        CHECK(!out.raised && botNoSpot.resurrections == 0 && botNoSpot.corpseBones == 0);
        CHECK(botNoSpot.corpsePresent && !botNoSpot.alive);
        CHECK(reviveWait == 777);
        CHECK(fake::teleports.empty());
    }

    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    std::printf("RESULT: %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
