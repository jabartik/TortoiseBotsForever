// Standalone check of host/TbEngineMapPure.h: the engine rule for a bot that stands on another map than its master. No game types, no server.
//   cd <worktree> && clang++ -std=c++20 -I forever/src forever/tools/test_engine_map.cpp -o /tmp/test_engine_map && /tmp/test_engine_map
#include "host/TbEngineMapPure.h"

#include <cstdio>

using TortoiseBots::EngineKeptOnOtherMap;
using TortoiseBots::BetterPortal;
using TortoiseBots::FollowsThroughPortal;
using TortoiseBots::RemembersCopy;
using TortoiseBots::HeldMovement;
using TortoiseBots::StaysOutside;
using TortoiseBots::PartyMemberOnMap;

namespace
{
int failures = 0;
int checks = 0;

void Check(bool ok, char const* what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL: %s\n", what);
    }
}
}

int main()
{
    // A party that landed in a dungeon while its commander stayed on the open-world map: the engine stays (a party member is on the bot's map, so the
    // engine has its party to follow and fight with; the run needs it after the worldport).
    Check(EngineKeptOnOtherMap(true, true, true), "alive, in an instance, its party is there: the engine stays");
    // Alone in the instance (no party on its map): nothing to follow, the engine goes as before.
    Check(!EngineKeptOnOtherMap(true, true, false), "alive, in an instance, no party there: the engine goes");
    // Open world, another map than the master: the host's catch-up teleport reunites them, the engine waits (no follow across maps).
    Check(!EngineKeptOnOtherMap(true, false, true), "alive, open world, party on the map: the engine goes");
    Check(!EngineKeptOnOtherMap(true, false, false), "alive, open world, no party: the engine goes");
    Check(EngineKeptOnOtherMap(true, false, false, false, true), "alive, open world, attacked: the engine stays and fights");
    Check(!EngineKeptOnOtherMap(true, true, false, false, true), "alive, alone in an instance, attacked: as before");
    Check(!EngineKeptOnOtherMap(false, false, false, false, true), "dead and still flagged in combat: not this rule");
    // A body has its own dead-engine rule; this one never keeps an engine for a dead bot.
    Check(!EngineKeptOnOtherMap(false, true, true), "dead, in an instance with its party: not this rule");

    // A ride order holds the bot's movement across the map flip: the engine stays so the ride's own dock end runs
    // (the ride is ticked by the bot pass, but the brain must not be dropped while the bot is still aboard).
    Check(EngineKeptOnOtherMap(true, false, false, true), "alive, another map, riding: the engine stays for the ride");
    Check(EngineKeptOnOtherMap(true, true, false, true), "alive, alone in an instance, riding: the engine stays too");
    Check(!EngineKeptOnOtherMap(false, false, false, true), "dead and riding: not this rule");
    Check(!EngineKeptOnOtherMap(true, false, false, false), "alive, another map, not riding: the engine goes");

    // "Its party is here" is a question about the group's MEMBERS, not about who leads: one member that is another character, in the world, not between
    // maps, on the bot's exact map (the same Map, so the same instance) is enough. The bot's own row never counts, so a lone leader has no party.
    Check(!PartyMemberOnMap(true, true, false, true), "the bot itself in its own group is no party beside it");
    Check(PartyMemberOnMap(false, true, false, true), "another member on the bot's map: its party is here");
    Check(!PartyMemberOnMap(false, false, false, true), "the member is not in the world: not here");
    Check(!PartyMemberOnMap(false, true, true, true), "the member is between maps: not here");
    Check(!PartyMemberOnMap(false, true, false, false), "the member is on another map (or another instance of the bot's map id): not here");
    Check(!PartyMemberOnMap(false, false, true, false), "not in the world, between maps, another map: not here");
    // The review's two cases: a group LEADER is not a lone member. Leading the group says nothing about the members standing beside it, and the
    // instance is split from the commander, not from the party.
    Check(!EngineKeptOnOtherMap(true, true, PartyMemberOnMap(true, true, false, true)), "a truly lone self-leader's engine goes, as for no party");
    Check(EngineKeptOnOtherMap(true, true, PartyMemberOnMap(false, true, false, true)),
        "a self-leader with another member in its instance keeps its engine");

    // The master went through a dungeon portal the bot stands by (args: master a player, in the bot's party, master in an instance,
    // bot in one, alive, in combat, told to stay, tried for this copy, yards to the portal).
    Check(FollowsThroughPortal(true, true, true, false, true, false, false, false, 3.0f), "at the portal: the bot walks in after him");
    Check(FollowsThroughPortal(true, true, true, false, true, false, false, false, 40.0f), "at the reach: walks in");
    Check(!FollowsThroughPortal(true, true, true, false, true, false, false, false, 41.0f), "farther off: `.bot summon` brings it");
    Check(!FollowsThroughPortal(false, true, true, false, true, false, false, false, 3.0f), "a bot or console master: ordered entries only");
    Check(!FollowsThroughPortal(true, false, true, false, true, false, false, false, 3.0f),
        "a commander outside the bot's party: his walk into a dungeon takes nobody along");
    Check(!FollowsThroughPortal(true, true, false, false, true, false, false, false, 3.0f), "the master is in the open world");
    Check(!FollowsThroughPortal(true, true, true, true, true, false, false, false, 3.0f), "the bot is in another dungeon");
    Check(!FollowsThroughPortal(true, true, true, false, false, false, false, false, 3.0f), "dead");
    Check(!FollowsThroughPortal(true, true, true, false, true, true, false, false, 3.0f), "in combat");
    Check(!FollowsThroughPortal(true, true, true, false, true, false, true, false, 3.0f), "told to stay: stays outside");
    Check(!FollowsThroughPortal(true, true, true, false, true, false, false, true, 3.0f), "refused once for this copy: not asked every pass");

    // The engine goes when the player's map changes, and the word it was told with it: every pass after the first asks what was held.
    // Args of StaysOutside: the last host order, whether it still waits for the engine, what the engine holds or held.
    for (char const* word : { "stay", "guard" })
    {
        HeldMovement held;
        Check(StaysOutside("follow", false, word), "first pass: the engine knows the word");
        held.Dropped(word, 0);
        Check(StaysOutside("follow", false, held.movement), "second pass, no engine: it still stays outside");
        Check(StaysOutside("follow", false, held.movement), "third pass: the same");
        Check(held.Rebuilt(0) == word, "the player is back out: the new engine is told it again");
        Check(held.movement.empty() && held.Rebuilt(0).empty(), "once");
        held.Dropped("", 0);
        Check(!StaysOutside("stay", false, held.movement), "a newer follow, then the engine goes: it walks in");
        held.Dropped(word, 0);
        Check(held.Rebuilt(389).empty() && held.movement.empty(), "on another map it follows again");
    }
    {
        HeldMovement held;
        held.Dropped("", 0);
        Check(!StaysOutside("follow", false, "") && !StaysOutside("follow", false, held.movement), "a bot that follows walks in, on either pass");
        held.Dropped("travel", 0);
        Check(StaysOutside("follow", false, held.movement), "a bot on its way somewhere of its own is not taken in");
        Check(held.Rebuilt(0).empty(), "the trip is no movement mode to give back");
    }
    Check(!StaysOutside("stay", false, ""), "an old host stay, then a chat follow: the engine's word counts");
    Check(StaysOutside("stay", true, ""), "a stay the engine has not run yet");
    Check(!StaysOutside("follow", true, "stay"), "a follow the engine has not run yet");

    // Two doors within reach (Scarlet Monastery's Library and Armory, 23 yd apart): the one whose far side is by the player, not the
    // one nearest the bot (args: bot's yards to the door, the player's yards from its far side, the best so far).
    Check(BetterPortal(30.0f, 5.0f, 1400.0f), "the door the player used wins over a nearer door");
    Check(!BetterPortal(7.0f, 1400.0f, 5.0f), "the nearer door into another wing does not");
    Check(!BetterPortal(41.0f, 5.0f, 1400.0f), "a door out of reach is none");

    // A party that formed inside a dungeon has no copy written down (args: a real player in the party, the copy is the party's own,
    // the copy's id, the id the party has): its copy is recorded, and nobody else's ever.
    Check(RemembersCopy(true, true, 3, 0), "formed inside: record the copy");
    Check(RemembersCopy(true, true, 4, 3), "the party's own newer copy replaces the old record");
    Check(!RemembersCopy(true, true, 3, 3), "already recorded");
    Check(!RemembersCopy(true, false, 3, 0), "a copy another party owns (the other group's bots, a party he left): never");
    Check(!RemembersCopy(true, true, 0, 0), "no instance id");
    Check(!RemembersCopy(false, true, 3, 0), "a bot party with a parked commander: unchanged");

    std::printf("%s: %d checks, %d failed\n", failures ? "FAIL" : "RESULT: PASS", checks, failures);
    return failures ? 1 : 0;
}
