// The rule for a bot that relogs between two dungeon runs. A bot-led run's party stays after the run ends; the bot's logout takes it out of that party
// (BotMgr::OnPlayerLogout), so at its next login the run finds it gone and the next `.tb run` refuses to start until it is re-added by hand. The ledger
// keeps the run party the bot logged out of, keyed by the bot's character guid: the leader, the party's group guid and the logout time. The login puts
// the bot back into that party (BotMgr::GroupWith) once, when the same group still exists, the leader is a bot out of combat and out of an instance, no
// run is active for that party and no real character is in it; a leader that was fighting, inside an instance or in a run keeps the entry for the next
// run start (which re-adds it). An entry older than kEntryTtlMs is spent.
// Pure functions and a plain table, no game type (forever/tools/test_run_relog.cpp). The glue is TbRun.cpp (NoteRelogLeave, RestoreRelogOnLogin,
// RejoinRelogOnStart).
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace relog
{
// A logout entry is spent after 30 minutes: a bot that comes back later is grouped by its leader by hand, not put into a party that has moved on.
constexpr std::uint32_t kEntryTtlMs = 30u * 60u * 1000u;

template <typename Guid>
struct Entry
{
    Guid leader;            // the run party's leader at the logout
    Guid group;             // the party's group guid at the logout (the login re-checks it)
    std::uint32_t atMs = 0; // the logout time (the server's millisecond clock)
};

// Milliseconds between two readings of the uint32 millisecond clock (wrap-safe: one subtraction, never a comparison).
inline std::uint32_t Elapsed(std::uint32_t nowMs, std::uint32_t atMs)
{
    return nowMs - atMs;
}

inline bool Expired(std::uint32_t nowMs, std::uint32_t atMs)
{
    return Elapsed(nowMs, atMs) >= kEntryTtlMs;
}

// Bot guid -> the run party it logged out of. Guid is the character guid type (ObjectGuid in the module; any ordered key in a test).
// World thread only (plain data, no lock).
template <typename Guid>
class Ledger
{
public:
    // A logout: `leader` is the bot-led run party's leader and `group` its group guid, or both empty when the bot was in no run party (the entry is
    // then dropped, never kept).
    void Note(Guid const& bot, Guid const& leader, Guid const& group, std::uint32_t nowMs)
    {
        if (leader.IsEmpty())
            entries_.erase(bot);
        else
        {
            Entry<Guid> entry;
            entry.leader = leader;
            entry.group = group;
            entry.atMs = nowMs;
            entries_[bot] = entry;
        }
    }
    // The bot's entry, or null. The caller decides what to do with it: a login that cannot rejoin keeps some entries (KeepForStart).
    Entry<Guid> const* Find(Guid const& bot) const
    {
        auto const it = entries_.find(bot);
        return it == entries_.end() ? nullptr : &it->second;
    }
    void Forget(Guid const& bot) { entries_.erase(bot); }
    // Drops every entry older than kEntryTtlMs: a login and a run start both prune, so the table never grows without bound.
    void Prune(std::uint32_t nowMs)
    {
        for (auto it = entries_.begin(); it != entries_.end();)
        {
            if (Expired(nowMs, it->second.atMs))
                it = entries_.erase(it);
            else
                ++it;
        }
    }
    bool Has(Guid const& bot) const { return entries_.count(bot) != 0; }
    std::size_t Size() const { return entries_.size(); }
    std::vector<std::pair<Guid, Entry<Guid>>> Entries() const
    {
        std::vector<std::pair<Guid, Entry<Guid>>> out;
        for (auto const& [bot, entry] : entries_)
            out.push_back({bot, entry});
        return out;
    }

private:
    std::map<Guid, Entry<Guid>> entries_;
};

enum class Verdict
{
    Expired,          // the entry is older than kEntryTtlMs
    GroupChanged,     // the leader's party is not the group it was at the logout (a new group, or none)
    AlreadyBound,     // the login already names a master (`.tb login <bot> <master>`, `.tb group`): that is the newer decision, never overridden
    AlreadyGrouped,   // the bot is in a party already (the core kept it, or a login joined it): nothing to do
    LeaderOffline,    // the leader is not in the world: the attempt is spent
    LeaderNotBot,     // the leader is a real character: a real character's party is never touched
    LeaderInCombat,   // the leader is fighting: the bot is not put into a fight it did not walk into
    LeaderInInstance, // the leader is on a dungeon or battleground map, or in a BG group: the bot does not follow it in
    RunActive,        // the party's run is still running: the entry waits for the next start
    PartyHasPlayer,   // a real character is in the leader's party: the bot is not added to it
    PartyNoRoom,      // the leader is not a party leader of a 5-character party with a free seat (a raid, a full party, or the leader lost the lead)
    Rejoin            // put the bot back into its leader's party
};

// What the login saw, in the order Decide reads it.
struct LoginFacts
{
    std::uint32_t elapsedMs = kEntryTtlMs; // since the logout note
    bool groupChanged = false;
    bool botBound = false;
    bool botGrouped = false;
    bool leaderOnline = false;
    bool leaderIsBot = false;
    bool leaderInCombat = false;
    bool leaderInInstance = false;
    bool runActive = false;
    bool partyHasPlayer = false;
    bool partyRoomy = false;
};

inline Verdict Decide(LoginFacts const& f)
{
    if (f.elapsedMs >= kEntryTtlMs)
        return Verdict::Expired;
    if (f.groupChanged)
        return Verdict::GroupChanged;
    if (f.botBound)
        return Verdict::AlreadyBound;
    if (f.botGrouped)
        return Verdict::AlreadyGrouped;
    if (!f.leaderOnline)
        return Verdict::LeaderOffline;
    if (!f.leaderIsBot)
        return Verdict::LeaderNotBot;
    if (f.leaderInCombat)
        return Verdict::LeaderInCombat;
    if (f.leaderInInstance)
        return Verdict::LeaderInInstance;
    if (f.runActive)
        return Verdict::RunActive;
    if (f.partyHasPlayer)
        return Verdict::PartyHasPlayer;
    if (!f.partyRoomy)
        return Verdict::PartyNoRoom;
    return Verdict::Rejoin;
}

// A refusal that keeps the entry: its reason is the leader's moment (a fight, an instance, a run), not the party itself, so the next run start of that
// leader re-adds the bot from the ledger. Every other refusal spends the entry.
inline bool KeepForStart(Verdict verdict)
{
    return verdict == Verdict::LeaderInCombat || verdict == Verdict::LeaderInInstance || verdict == Verdict::RunActive;
}

inline char const* Text(Verdict verdict)
{
    switch (verdict)
    {
        case Verdict::Expired: return "expired";
        case Verdict::GroupChanged: return "group-changed";
        case Verdict::AlreadyBound: return "already-bound";
        case Verdict::AlreadyGrouped: return "already-grouped";
        case Verdict::LeaderOffline: return "leader-offline";
        case Verdict::LeaderNotBot: return "leader-not-bot";
        case Verdict::LeaderInCombat: return "leader-in-combat";
        case Verdict::LeaderInInstance: return "leader-in-instance";
        case Verdict::RunActive: return "run-active";
        case Verdict::PartyHasPlayer: return "party-has-player";
        case Verdict::PartyNoRoom: return "party-no-room";
        case Verdict::Rejoin: return "rejoin";
    }
    return "none";
}
}
}
}
