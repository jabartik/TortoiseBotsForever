// Standalone check of host/TbAddedDungeonJoinPure.h: a party bot of a real player that was just added and waits for its
// placement when the player stands in a dungeon. No game types, no server.
//   cd <worktree> && g++ -std=c++17 -O1 -Wall -Wextra -I forever/src \
//     forever/tools/test_added_dungeon_join.cpp -o /tmp/test_added_dungeon_join && /tmp/test_added_dungeon_join
#include "host/TbAddedDungeonJoinPure.h"

#include <cstdio>
#include <string>

using namespace tbhost::addedjoin;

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

Facts Added()
{
    Facts f;
    f.justAdded = true;
    f.inPartyOfRealPlayer = true;
    f.masterInDungeon = true;
    f.ready = true;
    return f;
}

void TestRecordedOrderOfEvents()
{
    // The recorded order: the bot enters the world on its old dungeon map while the player is outside, then the player
    // walks into his dungeon. The bot is brought in once (the existing summon), and gets its controller.
    Facts f = Added();
    f.masterInDungeon = false;
    Check(Decide(f) == Action::None, "player outside: nothing to do");
    f.masterInDungeon = true;
    Check(Decide(f) == Action::Summon, "player enters the dungeon: the bot is brought in");
    Outcome started = Resolve(Action::Summon, true, "", "", "Wtrwar");
    Check(!started.message, "a started summon says nothing in chat");
    Check(started.controller, "the bot gets its controller");
    // Next tick it stands beside the player: the once-per-login decision does not run again.
    f.placed = true;
    Check(Decide(f) == Action::None, "placed after the bring-in: done");
}

void TestPlayerWalksInBeforeAndAfterPlacement()
{
    // Before the placement: the player is already in the dungeon while the bot is still loading (or entering).
    Facts before = Added();
    before.ready = false;
    Check(Decide(before) == Action::Wait, "not in the world yet: wait, decide nothing");
    before.ready = true;
    Check(Decide(before) == Action::Summon, "ready: the bot is brought into the copy the player stands in");
    Check(!Resolve(Action::Summon, true, "", "", "Wtrpri").message, "brought in without a refusal line");

    // After the placement: the bot already stands next to the player and the player walks in. The ordinary portal walk
    // owns that case; the added-bot rule stays out of it.
    Facts after = Added();
    after.placed = true;
    Check(Decide(after) == Action::None, "placed first, then the player walks in: not this rule");
}

void TestCopyOfSameDungeonNumberInAnotherInstance()
{
    // Same map id, another instance: not the player's copy (sameCopy is false), so the summon is asked and its own
    // shared check refuses `already-on-map`. One line says the reason and what to do.
    Facts f = Added();
    Check(Decide(f) == Action::Summon, "another instance of the same dungeon is asked of the shared summon");
    Outcome refused = Resolve(Action::Summon, false,
        "Wtrwar stands in another instance of that map: it must leave it first "
        "(the core aborts an entry check for a player on that map)", "already-on-map", "Wtrwar");
    Check(refused.message, "another instance: one chat line");
    Check(refused.reason.find("another instance") != std::string::npos, "the line names the reason");
    Check(refused.reason.find(".bot summon Wtrwar") != std::string::npos, "the line says what to do");
    Check(refused.controller, "the bot still gets its controller where it stands");
}

void TestFullCopy()
{
    Facts f = Added();
    Check(Decide(f) == Action::Summon, "the summon asks the copy's own entry rules");
    Outcome refused = Resolve(Action::Summon, false, "the instance is full (TransferAbortReason 2)", "full", "Wtrpri");
    Check(refused.message, "a full copy: one chat line");
    Check(refused.reason.find("full") != std::string::npos, "the line names the reason");
    Check(refused.reason.find(".bot summon Wtrpri") != std::string::npos, "the line says what to do");
    Check(refused.controller, "the bot still gets its controller where it stands");
}

void TestBenchFight()
{
    Facts f = Added();
    f.benchFight = true;
    Check(Decide(f) == Action::RefuseBench, "a bench fight holds the bot: no bring-in");
    Outcome refused = Resolve(Action::RefuseBench, false, "", "", "Wtrmag");
    Check(refused.message, "a bench fight: one chat line");
    Check(refused.reason.find("bench") != std::string::npos, "the line names the bench fight");
    Check(refused.reason.find(".bot summon Wtrmag") != std::string::npos, "the line says what to do");
    Check(refused.controller, "the bot still gets its controller where it stands");
}

void TestStayOrderRefusesTheBringIn()
{
    // A bot told to stay outside (an open movement order) is not summoned into the dungeon and keeps its controller.
    Facts f = Added();
    f.staysOutside = true;
    Check(Decide(f) == Action::RefuseStay, "a movement order keeps the bot outside: no summon");
    Outcome refused = Resolve(Action::RefuseStay, false, "", "", "Wtrstay");
    Check(refused.message, "a movement order: one chat line");
    Check(refused.reason.find("movement order") != std::string::npos, "the line names the movement order");
    Check(refused.reason.find(".bot summon Wtrstay") != std::string::npos, "the line says what to do");
    Check(refused.controller, "the bot keeps its controller where it stands");
}

void TestOtherRefusalsAndEmptyText()
{
    Facts bg = Added();
    bg.battlegroundOrArena = true;
    Check(Decide(bg) == Action::RefuseBattleground, "a battleground or arena refuses the bring-in");
    Outcome bgOut = Resolve(Action::RefuseBattleground, false, "", "", "Wtrrog");
    Check(bgOut.message && bgOut.reason.find("battleground") != std::string::npos &&
        bgOut.reason.find(".bot summon Wtrrog") != std::string::npos, "battleground line: reason and action");

    Facts fight = Added();
    fight.partyFighting = true;
    Check(Decide(fight) == Action::RefusePartyFight, "a fight in the player's copy refuses the bring-in");
    Outcome fightOut = Resolve(Action::RefusePartyFight, false, "", "", "Wtrrog");
    Check(fightOut.message && fightOut.reason.find("fighting") != std::string::npos &&
        fightOut.reason.find(".bot summon Wtrrog") != std::string::npos, "party-fight line: reason and action");

    Outcome empty = Resolve(Action::Summon, false, "", "other", "Wtrrog");
    Check(empty.message && empty.reason.find("cannot enter") != std::string::npos,
        "an empty shared refusal still has a reason");

    // Not this rule at all: another player's bot, a bot not in the party, or the same copy.
    Facts other = Added();
    other.inPartyOfRealPlayer = false;
    Check(Decide(other) == Action::None, "not the player's party bot: not this rule");
    Facts same = Added();
    same.sameCopy = true;
    Check(Decide(same) == Action::None, "already in the same copy: not this rule");
    Facts none = Added();
    none.justAdded = false;
    Check(Decide(none) == Action::None, "not just added: not this rule");
}
}

int main()
{
    TestRecordedOrderOfEvents();
    TestPlayerWalksInBeforeAndAfterPlacement();
    TestCopyOfSameDungeonNumberInAnotherInstance();
    TestFullCopy();
    TestBenchFight();
    TestStayOrderRefusesTheBringIn();
    TestOtherRefusalsAndEmptyText();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
