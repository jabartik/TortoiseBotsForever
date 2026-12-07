// Standalone check of host/run/TbRunRelogPure.h: a bot that logs out of a bot-led run's party keeps that leader and group through the logout and gets
// the party back at its next login, once; a login that names a master, is grouped already, finds the leader offline, not a bot, fighting, in an
// instance or in a run, or the party changed, has a real character in it or no free seat is refused, and only the leader's moment keeps the entry
// for the next run start. An entry older than 30 minutes is spent.
//   cd <worktree> && clang++ -std=c++20 -I forever/src forever/tools/test_run_relog.cpp -o /tmp/test_run_relog && /tmp/test_run_relog
#include "host/run/TbRunRelogPure.h"

#include <cstdio>
#include <string>

using TortoiseBots::run::relog::Decide;
using TortoiseBots::run::relog::Elapsed;
using TortoiseBots::run::relog::Entry;
using TortoiseBots::run::relog::Expired;
using TortoiseBots::run::relog::KeepForStart;
using TortoiseBots::run::relog::kEntryTtlMs;
using TortoiseBots::run::relog::Ledger;
using TortoiseBots::run::relog::LoginFacts;
using TortoiseBots::run::relog::Text;
using TortoiseBots::run::relog::Verdict;

namespace
{
int failures = 0;
int checks = 0;

void Check(bool ok, std::string const& what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL: %s\n", what.c_str());
    }
}

// A guid stand-in: 0 is the empty guid, like ObjectGuid::Empty.
struct Guid
{
    unsigned value = 0;
    bool IsEmpty() const { return value == 0; }
    bool operator==(Guid const& other) const { return value == other.value; }
    bool operator!=(Guid const& other) const { return value != other.value; }
    bool operator<(Guid const& other) const { return value < other.value; }
};

Guid G(unsigned value)
{
    Guid g;
    g.value = value;
    return g;
}

// The facts of a login that would rejoin, with one fact changed per test.
LoginFacts Rejoinable()
{
    LoginFacts f;
    f.elapsedMs = 1000;
    f.groupChanged = false;
    f.botBound = false;
    f.botGrouped = false;
    f.leaderOnline = true;
    f.leaderIsBot = true;
    f.leaderInCombat = false;
    f.leaderInInstance = false;
    f.runActive = false;
    f.partyHasPlayer = false;
    f.partyRoomy = true;
    return f;
}
}

int main()
{
    constexpr unsigned kBot = 7, kOtherBot = 8, kLeader = 3, kGroup = 11;

    // 1. The logout entry survives and maps back to the same leader, group and time.
    {
        Ledger<Guid> ledger;
        ledger.Note(G(kBot), G(kLeader), G(kGroup), 5000);
        Entry<Guid> const* entry = ledger.Find(G(kBot));
        Check(entry != nullptr, "a logout with a run party leaves an entry");
        Check(ledger.Size() == 1, "one entry after one logout");
        Check(entry && entry->leader == G(kLeader), "the entry names the same leader");
        Check(entry && entry->group == G(kGroup), "the entry names the same group");
        Check(entry && entry->atMs == 5000, "the entry keeps the logout time");
        Check(ledger.Find(G(kOtherBot)) == nullptr, "another bot has no entry");
        ledger.Forget(G(kBot));
        Check(!ledger.Has(G(kBot)) && ledger.Size() == 0, "a forgotten entry is gone");
    }

    // 2. A logout out of no run party (empty leader) drops an older entry and records nothing.
    {
        Ledger<Guid> ledger;
        ledger.Note(G(kBot), G(kLeader), G(kGroup), 1000);
        ledger.Note(G(kBot), Guid(), Guid(), 2000);
        Check(!ledger.Has(G(kBot)), "a logout with no run party forgets the bot");
    }

    // 3. A later logout replaces the leader, the group and the time (the bot moved to another run party before it logged out).
    {
        Ledger<Guid> ledger;
        ledger.Note(G(kBot), G(kLeader), G(kGroup), 1000);
        ledger.Note(G(kBot), G(5), G(12), 9000);
        Entry<Guid> const* entry = ledger.Find(G(kBot));
        Check(entry && entry->leader == G(5) && entry->group == G(12) && entry->atMs == 9000, "the newest run party is the one kept");
    }

    // 4. The 30-minute bound, including a wrapped clock.
    Check(kEntryTtlMs == 30u * 60u * 1000u, "the entry lives exactly 30 minutes");
    Check(Elapsed(5000, 1000) == 4000, "elapsed is a plain subtraction");
    Check(!Expired(1000 + kEntryTtlMs - 1, 1000), "a second under 30 minutes is still live");
    Check(Expired(1000 + kEntryTtlMs, 1000), "30 minutes exactly is spent");
    Check(!Expired(kEntryTtlMs - 1, 0), "the first 30 minutes are live");
    Check(Elapsed(0x00000010u, 0xFFFFFFF0u) == 32u, "a wrapped clock keeps the subtraction unsigned");
    Check(!Expired(0x00000010u, 0xFFFFFFF0u), "a wrapped clock reads 32 ms, not a spent entry");

    // 5. Pruning drops the spent entries only.
    {
        Ledger<Guid> ledger;
        ledger.Note(G(kBot), G(kLeader), G(kGroup), 1000);
        ledger.Note(G(kOtherBot), G(kLeader), G(kGroup), kEntryTtlMs + 1000);
        Check(ledger.Size() == 2, "two entries before the prune");
        ledger.Prune(kEntryTtlMs + 1000);
        Check(!ledger.Has(G(kBot)), "the entry past 30 minutes is pruned");
        Check(ledger.Has(G(kOtherBot)), "the entry under 30 minutes stays");
        // Entries() hands the run start what it has to re-add.
        auto const all = ledger.Entries();
        Check(all.size() == 1 && all[0].first == G(kOtherBot) && all[0].second.leader == G(kLeader), "the start reads bot, leader and group");
    }

    // 6. The login rule: every verdict, and the order of the checks.
    Check(Decide(Rejoinable()) == Verdict::Rejoin, "unbound bot, leader online, party roomy: rejoin");
    {
        LoginFacts f = Rejoinable();
        f.elapsedMs = kEntryTtlMs;
        Check(Decide(f) == Verdict::Expired, "an entry at 30 minutes is spent");
        f.groupChanged = true;
        Check(Decide(f) == Verdict::Expired, "expiry is checked first");
    }
    {
        LoginFacts f = Rejoinable();
        f.groupChanged = true;
        Check(Decide(f) == Verdict::GroupChanged, "the leader's group is not the one noted at logout");
        f.botBound = true;
        Check(Decide(f) == Verdict::GroupChanged, "the group is re-checked before the bot's own state");
    }
    // A leader that regrouped with others has a new group guid, never the party of the logout.
    {
        LoginFacts f = Rejoinable();
        f.groupChanged = true;
        Check(Decide(f) == Verdict::GroupChanged, "a leader regrouped with others is a different party");
        Check(!KeepForStart(Decide(f)), "a regrouped leader's entry is dropped, not retried");
    }
    {
        LoginFacts f = Rejoinable();
        f.botBound = true;
        Check(Decide(f) == Verdict::AlreadyBound, "a login that named a master is never overridden");
        f.botGrouped = true;
        Check(Decide(f) == Verdict::AlreadyBound, "bound is checked before grouped");
    }
    {
        LoginFacts f = Rejoinable();
        f.botGrouped = true;
        Check(Decide(f) == Verdict::AlreadyGrouped, "a bot already in a party is left alone");
        f.leaderOnline = false;
        Check(Decide(f) == Verdict::AlreadyGrouped, "grouped is checked before the leader");
    }
    {
        LoginFacts f = Rejoinable();
        f.leaderOnline = false;
        Check(Decide(f) == Verdict::LeaderOffline, "an offline leader: the attempt is spent");
        f.leaderIsBot = false;
        Check(Decide(f) == Verdict::LeaderOffline, "offline is checked before the leader's kind");
    }
    {
        LoginFacts f = Rejoinable();
        f.leaderIsBot = false;
        Check(Decide(f) == Verdict::LeaderNotBot, "a real character's party is never touched");
        f.leaderInCombat = true;
        Check(Decide(f) == Verdict::LeaderNotBot, "the leader's kind is checked before its moment");
    }
    {
        LoginFacts f = Rejoinable();
        f.leaderInCombat = true;
        Check(Decide(f) == Verdict::LeaderInCombat, "a fighting leader gets no bot");
        f.leaderInInstance = true;
        Check(Decide(f) == Verdict::LeaderInCombat, "combat is checked before the instance");
    }
    {
        LoginFacts f = Rejoinable();
        f.leaderInInstance = true;
        Check(Decide(f) == Verdict::LeaderInInstance, "a leader in a dungeon or a battleground gets no bot");
        f.runActive = true;
        Check(Decide(f) == Verdict::LeaderInInstance, "the instance is checked before the run");
    }
    {
        LoginFacts f = Rejoinable();
        f.runActive = true;
        Check(Decide(f) == Verdict::RunActive, "a running party gets no login rejoin");
        f.partyHasPlayer = true;
        Check(Decide(f) == Verdict::RunActive, "the run is checked before the party's people");
    }
    {
        LoginFacts f = Rejoinable();
        f.partyHasPlayer = true;
        Check(Decide(f) == Verdict::PartyHasPlayer, "a real character in the party keeps the bot out");
        f.partyRoomy = false;
        Check(Decide(f) == Verdict::PartyHasPlayer, "the party's people are checked before its room");
    }
    {
        LoginFacts f = Rejoinable();
        f.partyRoomy = false;
        Check(Decide(f) == Verdict::PartyNoRoom, "a full party or a raid gets no bot");
    }

    // 7. Only the leader's moment keeps the entry for the next run start.
    Check(KeepForStart(Verdict::LeaderInCombat), "a fight ends: the next start re-adds");
    Check(KeepForStart(Verdict::LeaderInInstance), "the instance is the run's own map: the next start re-adds");
    Check(KeepForStart(Verdict::RunActive), "the run ends: the next start re-adds");
    Check(!KeepForStart(Verdict::Expired), "an expired entry is dropped");
    Check(!KeepForStart(Verdict::GroupChanged), "another party is never rejoined");
    Check(!KeepForStart(Verdict::LeaderOffline), "an offline leader spends the entry");
    Check(!KeepForStart(Verdict::LeaderNotBot), "a real character's party is never rejoined");
    Check(!KeepForStart(Verdict::PartyHasPlayer), "a party with a real character is never rejoined");
    Check(!KeepForStart(Verdict::PartyNoRoom), "a party without a seat is not retried");
    Check(!KeepForStart(Verdict::Rejoin), "a rejoin spends the entry");

    // 8. Every verdict has a log word.
    for (Verdict v : {Verdict::Expired, Verdict::GroupChanged, Verdict::AlreadyBound, Verdict::AlreadyGrouped, Verdict::LeaderOffline,
             Verdict::LeaderNotBot, Verdict::LeaderInCombat, Verdict::LeaderInInstance, Verdict::RunActive, Verdict::PartyHasPlayer,
             Verdict::PartyNoRoom, Verdict::Rejoin})
        Check(Text(v)[0] != '\0', "every verdict has a log word");

    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
