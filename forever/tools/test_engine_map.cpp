// Standalone check of host/TbEngineMapPure.h: the engine rule for a bot that stands on another map than its master. No game types, no server.
//   cd <worktree> && clang++ -std=c++20 -I forever/src forever/tools/test_engine_map.cpp -o /tmp/test_engine_map && /tmp/test_engine_map
#include "host/TbEngineMapPure.h"
#include "host/TbEnterPure.h"
#include "host/MovementOrderPure.h"

#include <cstdio>
#include <string>
#include <vector>

using TortoiseBots::EngineKeptOnOtherMap;
using TortoiseBots::DeadEngineKeptOnOtherMap;
using TortoiseBots::AloneInOldCopyKeepsController;
using TortoiseBots::FollowsThroughPortal;
using TortoiseBots::RemembersCopy;
using TortoiseBots::MovementOrder;
using TortoiseBots::GoesBackToHold;
using TortoiseBots::EditedMovement;
using TortoiseBots::PlayersMovementOrder;
using TortoiseBots::SavedMovement;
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

// A host as the module keeps it: the one value, and the engine's own movement, which a rebuild takes from the saved settings.
struct Host
{
    MovementOrder order;
    std::string engine = "follow";
    std::vector<std::string> saved;

    void Tell(std::string const& verb, bool worked = true, bool fromRun = false, bool placement = false)
    {
        if (PlayersMovementOrder(fromRun, placement, worked ? "ok" : "fail:" + verb))
            order.Given(verb, 0, 1.0f, 2.0f, 3.0f);
    }
    void Save(bool lent) { saved = { "food", engine }; SavedMovement(saved, order.word, lent); }
    // A new engine: the saved list first, the player's word over it.
    std::string Rebuild(std::uint32_t map = 0)
    {
        engine = saved.empty() ? "follow" : saved.back();
        if (std::string const word = order.On(map); !word.empty())
            engine = word;
        return engine;
    }
    bool Outside() const { return StaysOutside("follow", false, false, order.On(0)); }
};

void TestThePlayersMovementOrder()
{
    // Review 1: a parked bot walked through the portal on the second pass.
    for (char const* word : { "stay", "guard" })
    {
        Host h;
        h.Tell(word);
        Check(h.Outside() && h.Outside() && h.Outside(), "told to hold: outside on every pass, engine or none");
        Check(h.Rebuild() == word && h.Rebuild() == word, "the player is back out, twice: it still holds");
        Check(h.Rebuild(389) == "follow", "on another map it follows");
        h.Tell("follow");
        Check(!h.Outside() && h.Rebuild() == "follow", "a newer follow: it walks in");
    }
    Check(!Host().Outside(), "a bot told nothing walks in");
    Check(StaysOutside("stay", true, false, "") && StaysOutside("guard", true, false, "follow"), "a stay the engine has not run yet");
    Check(!StaysOutside("follow", true, false, "stay"), "a follow the engine has not run yet");
    Check(!StaysOutside("stay", false, false, "follow"), "an old host stay, then a chat follow");
    Check(StaysOutside("come", false, true, "") && StaysOutside("come", false, true, "follow"), "a placed bot keeps its place at the door");
    Check(!StaysOutside("follow", true, true, ""), "placed, then told to follow: it walks in");
    {   // Told to stay on one map, it caught up with its player on another: the stay is over, also back on the first map.
        MovementOrder order;
        order.Given("stay", 0, 1.0f, 2.0f, 3.0f);
        order.WentAlong(0, true, false);
        Check(order.On(0) == "stay", "still there: it stays");
        order.WentAlong(1, false, false);
        Check(order.On(0) == "stay", "a dead bot's ghost on another map went along with nobody");
        order.WentAlong(1, true, false);
        Check(order.On(1) == "follow" && order.On(0) == "follow", "it went along: it follows there and back here");
        MovementOrder none;
        none.WentAlong(1, true, false);
        Check(none.word.empty(), "nothing told, nothing written");
    }
    {   // Summoned from another map, then told to stay: Think runs before the landing is noted, and the stay is for the landing.
        MovementOrder order;
        order.Given("stay", 0, 1.0f, 2.0f, 3.0f);
        order.WentAlong(1, true, true);
        order.Given("landed", 1, 7.0f, 8.0f, 9.0f);
        order.WentAlong(1, true, false);
        Check(order.On(1) == "stay" && order.x == 7.0f, "it stays where it landed");
        order.WentAlong(2, true, false);
        Check(order.On(2) == "follow", "the summon is over: the next map ends the hold");
    }
    {   // An order by strategy edit (`nc`), run on an engine that takes the signs as Engine::ChangeStrategy does: adding a mode takes the
        // others off. What counts is what the whole list left.
        struct Row { char const* before; char const* list; char const* after; };
        Row const rows[] = {
            { "follow", "+stay", "stay" },
            { "stay", "+food,-stay", "follow" },
            { "follow", "-follow,+stay", "stay" },
            { "follow", "+stay,-follow", "stay" },
            { "stay", "+follow", "follow" },
            { "stay", "+wander", "follow" },
            { "stay", "+guard", "guard" },
            { "follow", "~stay", "stay" },
            { "stay", "~stay", "follow" },
            { "stay", "~stay,~stay", "stay" },
            { "follow", "~stay,~stay", "follow" },
            { "stay", "~guard,-guard", "follow" },      // the toggle took the stay off, and nothing put it back
            { "guard", "~guard", "follow" },
            { "stay", "+food,-threat", "stay" },        // names no movement mode
            { "", "+food", "" },
            { "stay", "+stay fed", "stay" },
            { "follow", "stay", "follow" },             // no sign: the engine does nothing
            { "stay", "follow", "stay" },
            { "stay", "?follow", "stay" },
            { "follow", " +stay", "follow" },           // a space is no sign either
            { "stay", ",,+food,", "stay" },
            { "follow", "", "follow" },
            { "", "-follow", "" },                      // switching follow off is no follow order
            { "", "+a,-follow", "" },                   // judged entry by entry
            { "stay", "-follow", "stay" },              // another hold stays
        };
        for (Row const& row : rows)
        {
            std::string mode = row.before;              // the engine's one movement mode
            std::string const list = std::string(row.list) + ",";
            for (std::size_t from = 0, comma; (comma = list.find(',', from)) != std::string::npos; from = comma + 1)
            {
                std::string const edit = list.substr(from, comma - from), name = edit.empty() ? "" : edit.substr(1);
                if (name != "stay" && name != "guard" && name != "follow" && name != "wander")
                    continue;
                if (edit[0] == '+' || (edit[0] == '~' && mode != name))
                    mode = name;
                else if ((edit[0] == '-' || edit[0] == '~') && mode == name)
                    mode.clear();
            }
            MovementOrder order;
            order.Given(row.before, 0, 1.0f, 2.0f, 3.0f);
            order.Given(EditedMovement(row.list, [&mode](std::string const& name) { return name == mode; }), 0, 1.0f, 2.0f, 3.0f);
            Check(order.word == row.after, row.list);
        }
        Check(EditedMovement("-follow", [](std::string const&) { return false; }).empty(),
            "switching follow off is no order to follow");
        Check(EditedMovement("~follow", [](std::string const&) { return false; }).empty(),
            "a follow toggle switched off is no order to follow");
        Check(EditedMovement("+a,-follow", [](std::string const&) { return false; }).empty(),
            "a list is judged entry by entry: +a then -follow is no order to follow");
        Check(EditedMovement("~follow", [](std::string const& name) { return name == "follow"; }) == "follow",
            "a follow toggle switched on is an order to follow");
    }
    {   // Review 1: giving a role back undid a newer stay; it ends on the one value.
        Host h;
        h.Tell("follow");
        h.Tell("stay");
        Check(h.order.Holds() && h.order.On(0) == "stay", "a role given back finds the stay");
    }
    {   // Review 1: a stay from before the run came back after a relog.
        Host h;
        h.Tell("stay");
        h.engine = "stay";
        h.Tell("stay", true, true);         // the run's own
        h.Tell("follow");                   // the player's, in the end fight
        h.Save(true);
        Check(h.saved.back() == "follow" && h.Rebuild() == "follow", "saved before the release: follow comes back");
    }
    {   // Review 2: a follow turned back into a saved stay after two rebuilds.
        Host h;
        h.Tell("stay");
        h.engine = "stay";
        h.Save(false);
        Check(h.saved.back() == "stay", "the toggle saved the stay");
        h.Tell("follow");
        Check(h.Rebuild() == "follow" && h.Rebuild() == "follow", "two rebuilds with no new save");
    }
    {   // Review 2: a placement became a permanent stay when the commander relogged.
        Host h;
        h.Tell("come", true, false, true);
        h.engine = "stay";
        Check(h.order.word.empty(), "a placement's walk is no order to stay");
        Check(h.Rebuild() == "follow", "he is back within the grace: it follows");
        h.engine = "stay";
        h.Save(true);
        Check(h.saved.back() == "follow", "a save while placed keeps no stay");
        h.Tell("stay");
        h.Tell("come", true, false, true);
        Check(h.order.word == "stay", "placed from a stay: back to the stay");
    }
    {   // Review 2: summon said follow while the stay came back (engine off, summon, engine on).
        Host h;
        h.Tell("stay");
        h.Tell("follow");                   // the landing, with or without an engine
        Check(h.Rebuild() == "follow", "summoned: it follows");
        h.Tell("guard");
        h.order.Given("landed", 1, 7.0f, 8.0f, 9.0f);
        Check(h.order.word == "guard" && h.order.map == 1 && h.order.x == 7.0f, "told to guard after the summon: it guards where it landed");
        MovementOrder none;
        none.Given("landed", 1, 7.0f, 8.0f, 9.0f);
        Check(none.word.empty() && none.map == 0, "a landing alone is no order");
    }
    for (char const* word : { "guard", "stay" })
    {   // Review 2: the end clean-up overwrote a chat guard or stay given in the end fight.
        Host h;
        h.Tell("follow", true, true);
        h.Tell(word);
        h.Tell("stay", true, true);         // the run's last hold
        Check(h.order.word == word, "the run's end finds what the player said");
    }
    {   // Review 2: a failed engine creation used the hold up. Reading takes nothing.
        Host h;
        h.Tell("guard");
        (void)h.order.On(0);
        Check(h.Rebuild() == "guard", "the next try still has it");
    }
    {   // Review 2: a follow that failed cleared the stay from before the run.
        Host h;
        h.Tell("stay");
        h.Tell("follow", false);
        Check(h.order.word == "stay", "a failed follow changes nothing");
    }
    // An attack on a friendly unit: the stay was taken off the engine before the attack was refused.
    for (char const* verb : { "attack", "assist", "focus", "pull", "pullback" })
    {
        Host h;
        h.Tell("stay");
        h.Tell(verb, false);
        Check(h.order.word == "stay" && h.Outside() && h.Rebuild() == "stay", "a failed attack is no order to follow");
        h.Tell(verb);
        Check(h.order.word == "follow", "one that worked ends the stay");
    }
    Check(GoesBackToHold(false, true, false, true), "refused, and the stay is off the engine: it goes back on");
    Check(!GoesBackToHold(false, true, false, false), "the attack worked: the stay is over");
    Check(!GoesBackToHold(false, true, true, true), "a failed repair took nothing off");
    Check(!GoesBackToHold(false, false, false, true), "it stood on no hold before");
    Check(!GoesBackToHold(true, true, false, true), "a run's order is the run's to mend");
    // Orders that end a stay in the engine end it here; what moves nobody changes nothing.
    for (char const* verb : { "attack", "pull", "pullback", "assist", "focus", "flee", "free" })
    {
        Host h;
        h.Tell("stay");
        h.Tell(verb);
        Check(h.order.word == "follow", verb);
    }
    for (char const* verb : { "repair", "rest", "loot", "" })
    {
        Host h;
        h.Tell("stay");
        h.Tell(verb);
        Check(h.order.word == "stay", verb);
    }
    {
        Host h;
        h.Tell("guard");
        h.Tell("attack");
        Check(h.order.word == "guard" && h.order.x == 1.0f, "a guard that attacks keeps its post");
        h.Save(true);
        Check(h.saved.back() == "guard" && h.saved.size() == 2, "a save during a run writes the player's word once");
    }
    {   // Nothing told: the saved settings stand, but for what a run or a placement lent.
        std::vector<std::string> own = { "stay" }, lent = { "stay" };
        SavedMovement(own, "", false);
        SavedMovement(lent, "", true);
        Check(own[0] == "stay" && lent[0] == "follow", "a stay from the settings is kept, a lent one is not");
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

    // A dead bot of a party in its dungeon keeps its dead engine while its master is on another map (a released ghost, or
    // the walk back in): the dead kit answers a party member's resurrection offered to the body while the player is away.
    Check(DeadEngineKeptOnOtherMap(true, true, true, false), "dead, in its party's instance: the dead engine stays");
    Check(DeadEngineKeptOnOtherMap(true, true, true, true),
        "dead, in its party's instance, real master in group: the dead engine stays");
    Check(!DeadEngineKeptOnOtherMap(true, true, false, false),
        "dead, alone in the instance: no party to raise it, the engine goes");
    Check(DeadEngineKeptOnOtherMap(true, true, false, true),
        "dead, alone in another copy, real master in its group: the dead engine stays");
    Check(!DeadEngineKeptOnOtherMap(true, false, true, false), "dead, open world with the party there: not this rule");
    // A dead bot of a real player's own party keeps its dead engine outdoors too, when the player is on another map:
    // the dead kit releases it by the normal rule and accepts the party's resurrection.
    Check(DeadEngineKeptOnOtherMap(true, false, false, true),
        "dead, open world, master a real player in its group: the dead engine stays");
    Check(!DeadEngineKeptOnOtherMap(true, false, false, false),
        "dead, open world, no real master in its group (or a bot master / outside commander passed as false): goes");
    Check(!DeadEngineKeptOnOtherMap(false, true, true, true), "alive, instance, real master: not the dead-engine rule");
    Check(!DeadEngineKeptOnOtherMap(false, false, false, true), "alive, open world, real master: not the dead-engine rule");
    Check(!DeadEngineKeptOnOtherMap(false, true, true, false), "alive: not the dead-engine rule");

    // An alive bot left alone in an old instance copy while its player already stands outside keeps its controller there.
    Check(AloneInOldCopyKeepsController(true, true, false, false), "alive, alone in the old copy, player outside: keeps it");
    Check(!AloneInOldCopyKeepsController(true, true, false, true), "player in another instance: not this rule");
    Check(!AloneInOldCopyKeepsController(true, true, true, false), "party on the bot's map: EngineKeptOnOtherMap's case");
    Check(!AloneInOldCopyKeepsController(false, true, false, false), "dead: not this rule");
    Check(!AloneInOldCopyKeepsController(true, false, false, false), "open world: not this rule");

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

    {
        using namespace TortoiseBots::enterpure;
        auto const startsEntry = [](bool alive, bool fighting, bool tried)
        {
            return FollowsThroughPortal(true, true, true, false, alive, fighting, false, tried, 12.0f);
        };
        Check(!startsEntry(true, true, false) && startsEntry(true, false, false),
            "a bot fighting outside can start once combat ends");
        Check(!startsEntry(false, false, false), "a dead bot at the entrance stays outside");

        AtLeader leader{true, false, true, true, 7, 7, false};
        Check(FollowState(true, leader) == Follow::Ready, "the copy match releases the walking bot");
        leader.onTargetMap = false;
        Check(FollowState(true, leader) == Follow::LeaderRefused, "the player stepped back outside during the walk");

        bool const firstStarted = startsEntry(true, false, false);
        Check(firstStarted && !startsEntry(true, false, firstStarted) && startsEntry(true, false, false),
            "one bot starting its walk does not spend the resting bot's attempt");
    }

    using TortoiseBots::PortalReturnAllowed;
    auto followsFromRoad = [](bool returning, bool fighting = false, bool stays = false)
    {
        return FollowsThroughPortal(true, true, true, false, true, fighting, stays, false, 313.0f, returning);
    };
    bool const returning = PortalReturnAllowed(true, true, 7, 7);
    Check(followsFromRoad(returning), "returns to the same copy from 313 yd");
    Check(!followsFromRoad(PortalReturnAllowed(true, true, 7, 8)), "another copy keeps the distance limit");
    Check(!followsFromRoad(PortalReturnAllowed(false, true, 7, 7)), "the disabled option keeps the distance limit");
    Check(!followsFromRoad(PortalReturnAllowed(true, false, 7, 7)), "a raid keeps the distance limit");
    Check(!PortalReturnAllowed(true, true, 0, 0), "no recorded copy");
    Check(!followsFromRoad(returning, false, true), "a return still honors stay");
    Check(!followsFromRoad(returning, true), "a return waits for combat to end");
    Check(followsFromRoad(returning, false), "the return can proceed after combat");

    TestThePlayersMovementOrder();

    // Live 2026-12-24 (Scarlet Monastery): the bots stood by the Graveyard door, their player in the Armory. Two wings.
    {
        using TortoiseBots::PickPortalDoor;
        Check(PickPortalDoor({{3.0f, 1400.0f}, {60.0f, 20.0f}}) == 1, "the wing the player is in, though its door is past reach");
        Check(PickPortalDoor({{60.0f, 1400.0f}, {3.0f, 20.0f}}) == 1, "the near door that is his");
        Check(PickPortalDoor({{41.0f, 20.0f}, {900.0f, 1400.0f}}) == -1, "a bot at none of the doors takes none");
        Check(PickPortalDoor({}) == -1, "no door");
        Check(PickPortalDoor({{313.0f, 1400.0f}, {400.0f, 20.0f}}, returning) == 1,
            "return takes the door whose landing is closest to the player");
        Check(PickPortalDoor({}, returning) == -1, "a return still needs a door");
        // Two doors in reach (Library and Armory, 23 yd apart): the one by the player, not the one by the bot.
        Check(PickPortalDoor({{7.0f, 1400.0f}, {30.0f, 5.0f}}) == 1, "the door the player used wins over a nearer door");
        using TortoiseBots::PortalTransferQuiet;
        Check(PortalTransferQuiet(false), "a quiet party: the wing transfer runs");
        Check(!PortalTransferQuiet(true), "the party fights: the wing transfer waits");
        using TortoiseBots::SummonsAfterEntry;
        Check(SummonsAfterEntry(1200.0f, true, true, false, false), "a long way, all quiet: summoned");
        Check(!SummonsAfterEntry(150.0f, true, true, false, false), "150 yd is walked");
        Check(!SummonsAfterEntry(1200.0f, false, true, false, false), "another copy");
        Check(!SummonsAfterEntry(1200.0f, true, false, false, false), "a dead player");
        Check(!SummonsAfterEntry(1200.0f, true, true, true, false), "the party fights");
        Check(!SummonsAfterEntry(1200.0f, true, true, false, true), "a boss fight");
        // Live 2026-12-24, scenario 6: 270-320 yd behind, idle, for good, and nothing said.
        using TortoiseBots::BehindWatch;
        using TortoiseBots::WatchBehind;
        auto watch = [](BehindWatch& w, bool follows, float yd, int halfSeconds)
        {
            for (int i = 0; i < halfSeconds; ++i)
                WatchBehind(w, follows, yd, 500);
            return w.Behind();
        };
        BehindWatch w;
        Check(!watch(w, true, 300.0f, 40), "under 20 s: nothing yet");
        Check(watch(w, true, 300.0f, 1), "20 s no nearer: behind");
        Check(watch(w, true, 297.0f, 1), "a few yards is not coming");
        Check(!watch(w, true, 290.0f, 1), "it comes nearer: the clock starts again");
        Check(!watch(w, true, 150.0f, 100), "150 yd is not behind");
        Check(!watch(w, false, 300.0f, 100), "told to stay, dead or run-led: never");
        using TortoiseBots::BehindLine;
        Check(BehindLine({"Ab", "Cd"}, 312.6f, true) == "Ab, Cd are 312 yd behind (.bot summon brings them)",
            "a living player gets summon advice");
        Check(BehindLine({"Ab", "Cd"}, 312.6f, false) == "Your bots are up to 312 yd behind you.",
            "a dead player gets a distance without summon advice");
        using TortoiseBots::FarMembersLine;
        Check(FarMembersLine({}).empty(), "nobody far: no line");
        Check(FarMembersLine({"Ab", "Cd"}) == "waiting for Ab, Cd (over 150 yd away)", "one line names them");
    }

    {
        using TortoiseBots::PortalOutsideBatch;
        using TortoiseBots::PortalOutsideLine;
        PortalOutsideBatch<unsigned> batch;
        struct Candidate
        {
            unsigned id;
            bool fighting;
            bool stays;
        };
        auto const missedDoor = [&batch](unsigned copy, unsigned now, Candidate bot)
        {
            if (FollowsThroughPortal(true, true, true, false, true, bot.fighting, bot.stays, false, 0.0f))
                batch.Add(copy, now, bot.id);
        };
        for (unsigned id : {1u, 2u, 3u, 4u})
            missedDoor(7, 100, {id, false, false});
        Check(!batch.Due(7, 2099), "four bots wait for the collection window");
        Check(batch.Due(7, 2100) && batch.bots == std::vector<unsigned>{1, 2, 3, 4}, "four bots share one line");
        batch.bots.clear();
        batch.Finish(true, 2100);

        missedDoor(8, 3000, {1, false, false});
        missedDoor(8, 3001, {2, false, false});
        missedDoor(8, 3002, {3, true, false});
        missedDoor(8, 3003, {4, false, true});
        Check(batch.Due(8, 5000) && batch.bots == std::vector<unsigned>{1, 2},
            "the first line omits the fighting bot and the bot told to stay");
        batch.bots.clear();
        batch.Finish(true, 5000);
        missedDoor(8, 6000, {3, false, false});
        Check(batch.Due(8, 8000) && batch.bots == std::vector<unsigned>{3}, "the finished fight gets a second line");
        batch.bots.clear();
        batch.Finish(true, 8000);
        missedDoor(8, 9000, {4, false, false});
        Check(!batch.Due(8, 11000), "no third line in the same copy");

        missedDoor(9, 12000, {1, false, false});
        Check(!batch.Due(0, 13000) && !batch.Due(9, 14000), "leaving in the window cancels the line even on return");
        missedDoor(10, 14500, {1, false, false});
        missedDoor(11, 14600, {2, false, false});
        Check(batch.Due(11, 16600) && batch.bots == std::vector<unsigned>{2}, "a second copy uses its own batch");
        batch.bots.clear();
        batch.Finish(true, 16600);
        missedDoor(8, 17000, {4, false, false});
        Check(!batch.Due(8, 19000), "returning to a copy does not reset its limit");
        Check(PortalOutsideLine({}).empty(), "an empty batch has no line");
        Check(PortalOutsideLine({"Bot1"}) == "Bot1 is still outside because no entrance is within 40 yd. "
            "Bring it with .bot summon Bot1.",
            "one bot gets its own name");
        Check(PortalOutsideLine({"Bot1", "Bot2", "Bot3"}) ==
            "Bot1, Bot2 and Bot3 are still outside because no entrance is within 40 yd. "
            "Bring them with .bot summon Bot1 (one name at a time).",
            "one line names the bots and takes one name in the example command");
    }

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
