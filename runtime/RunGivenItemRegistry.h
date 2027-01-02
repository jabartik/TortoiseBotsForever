#pragma once

// The item instances a dungeon run handed to its bots (needed items, potions; later the sneak potion), and the only
// record of them. The items live in memory only (forever/src/host/run/TbRunGiveItems.cpp: never saved, never merged),
// so this registry is never saved either: it is empty after a restart, when the items are gone as well. A run end, a
// leaver or a joining player only MARKS an entry; the world thread's sweep takes the item back and drops the entry.
// The bot paths that move an item to someone else (GiveItemAction, SellAction, the vendor sale) refuse an item that is
// in here, and so do the module's own moves between bags (the bag upgrades of EquipAction and TbPoolBags, the unequip
// command): a lent item stays in its slot. A bot's upkeep and crafting leave it alone (host/TbRunLent.h).
//
// The free food and water (host/TbAutoFood.cpp) carry the same mark, as Kind::Ration: no run owns them and nothing takes them
// back. They leave a bot by being eaten, or thrown out to make way. Hired and pool ammunition under a real player
// (host/TbPartyAmmo.cpp) is Kind::Ammo (run 0): taken back when the hire ends or the real-player party is left.
// A dungeon run's refill (TbRunAmmo.cpp) is Kind::RunAmmo, the item cheat's stacks (host/TbFreeAmmo.cpp) are Kind::CheatAmmo
// and the starter rounds at login or maintenance are Kind::StarterAmmo, all run 0: guarded like any lent item.
// Entries are indexed by the bot's guid (ByBot) so no path walks the whole registry per bot.
// World thread only. Plain std, includable without core.

#include <cstdint>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace TortoiseBots
{
namespace RunGivenItems
{

enum class Kind : std::uint8_t
{
    Needed,      // the plan's needed items (keys, mallets): DecideGiveTick's holders
    Potion,      // the run's potions
    Ration,      // a bot's free food or water (run 0)
    Ammo,        // hired/pool free ammunition under a real player (run 0, taken back on leave/hire end)
    RunAmmo,     // a dungeon run's free ammunition (run 0, guarded, stays with the bot)
    CheatAmmo,   // the item cheat's free ammunition (run 0, guarded, stays with the bot)
    CheatPoison,
    StarterAmmo  // starter/maintenance rounds (run 0, guarded, stays with the bot)
};

inline bool IsFreeAmmoKind(Kind kind)
{
    return kind == Kind::Ammo || kind == Kind::RunAmmo || kind == Kind::CheatAmmo || kind == Kind::StarterAmmo;
}

struct Entry
{
    std::uint64_t bot = 0;      // the bot's character guid (low part)
    std::uint32_t run = 0;      // RunRec::runId of the run that gave it
    Kind kind = Kind::Needed;
    bool takeBack = false;      // the sweep destroys the item as soon as the bot is in the world
    std::uint32_t item = 0;     // the item entry lent
    std::uint32_t seen = 0;     // the stack's count when the sweep last saw it (0: already reported)
};

// Keyed by the item's guid (low part): guids are unique within one server process.
inline std::unordered_map<std::uint64_t, Entry>& All()
{
    static std::unordered_map<std::uint64_t, Entry> entries;
    return entries;
}

// Each bot's own item guids: the per-bot lookups of the refill paths never walk All().
inline std::unordered_map<std::uint64_t, std::unordered_set<std::uint64_t>>& ByBot()
{
    static std::unordered_map<std::uint64_t, std::unordered_set<std::uint64_t>> bots;
    return bots;
}

// Bots whose free-ammunition entries need a sweep although their periodic sweep is not due yet (a take-back was marked).
inline std::unordered_set<std::uint64_t>& DirtyBots()
{
    static std::unordered_set<std::uint64_t> dirty;
    return dirty;
}

// Test helper: drops every record and both indexes together.
inline void Clear()
{
    All().clear();
    ByBot().clear();
    DirtyBots().clear();
}

// A stack keeps the kind and the take-back it was made with: an existing entry is never overwritten.
inline bool Add(std::uint64_t itemGuidLow, std::uint64_t bot, std::uint32_t run, Kind kind, std::uint32_t item = 0,
    std::uint32_t count = 0)
{
    if (!itemGuidLow || All().count(itemGuidLow))
        return false;
    All()[itemGuidLow] = Entry{ bot, run, kind, false, item, count };
    ByBot()[bot].insert(itemGuidLow);
    return true;
}

inline void Remove(std::uint64_t itemGuidLow)
{
    auto it = All().find(itemGuidLow);
    if (it == All().end())
        return;
    auto bit = ByBot().find(it->second.bot);
    if (bit != ByBot().end())
    {
        bit->second.erase(itemGuidLow);
        if (bit->second.empty())
            ByBot().erase(bit);
    }
    All().erase(it);
}

// True: the run gave this item instance; it never leaves the bot but by the run's own take-back.
inline bool Has(std::uint64_t itemGuidLow)
{
    return !All().empty() && All().count(itemGuidLow) != 0;
}

inline bool IsRation(std::uint64_t itemGuidLow)
{
    auto const it = All().find(itemGuidLow);
    return it != All().end() && it->second.kind == Kind::Ration;
}

inline bool IsFreeAmmo(std::uint64_t itemGuidLow)
{
    auto const it = All().find(itemGuidLow);
    return it != All().end() && IsFreeAmmoKind(it->second.kind);
}

// The stack guids on record for `bot`, by its guid only.
inline std::unordered_set<std::uint64_t> const& GuidsOfBot(std::uint64_t bot)
{
    static std::unordered_set<std::uint64_t> const empty;
    auto const it = ByBot().find(bot);
    return it == ByBot().end() ? empty : it->second;
}

// The stacks of this item entry on record for `bot`. One that is used up stays on record until the run takes back:
// whoever asks what a bot holds looks for the stack in its bags (host/TbRunLent.h).
inline std::vector<std::uint64_t> GuidsOf(std::uint64_t bot, std::uint32_t item)
{
    std::vector<std::uint64_t> guids;
    for (std::uint64_t guid : GuidsOfBot(bot))
    {
        auto const it = All().find(guid);
        if (it != All().end() && it->second.item == item)
            guids.push_back(guid);
    }
    return guids;
}

// Marks `run`'s entries to be taken back: of `bot` (0 = every bot), of one kind or of all.
inline void TakeBack(std::uint32_t run, std::uint64_t bot = 0, Kind const* kind = nullptr)
{
    for (auto& [item, entry] : All())
        if (entry.run == run && (!bot || entry.bot == bot) && (!kind || entry.kind == *kind))
        {
            entry.takeBack = true;
            if (IsFreeAmmoKind(entry.kind))
                DirtyBots().insert(entry.bot);
        }
}

// The bots that hold an item of this kind for `run` which is not marked to go back.
inline std::vector<std::uint64_t> Holders(std::uint32_t run, Kind kind)
{
    std::vector<std::uint64_t> bots;
    for (auto const& [item, entry] : All())
    {
        if (entry.run != run || entry.kind != kind || entry.takeBack)
            continue;
        bool known = false;
        for (std::uint64_t bot : bots)
            known = known || bot == entry.bot;
        if (!known)
            bots.push_back(entry.bot);
    }
    return bots;
}

// The bots that hold anything for `run` which is not marked to go back.
inline std::vector<std::uint64_t> Bots(std::uint32_t run)
{
    std::vector<std::uint64_t> bots = Holders(run, Kind::Needed);
    std::vector<std::uint64_t> const potions = Holders(run, Kind::Potion);
    for (std::uint64_t bot : potions)
    {
        bool known = false;
        for (std::uint64_t other : bots)
            known = known || other == bot;
        if (!known)
            bots.push_back(bot);
    }
    return bots;
}

// The run host's answer to "is this bot still `run`'s, and the run live or waiting for its release" (set by the give).
using LoanLiveFn = bool (*)(std::uint32_t run, std::uint64_t bot);
inline LoanLiveFn& LoanLive()
{
    static LoanLiveFn live = nullptr;
    return live;
}

// True: a loan `bot` may not drink or use now. An item of its own is never barred.
inline bool Barred(std::uint64_t itemGuidLow, std::uint64_t bot)
{
    if (!Has(itemGuidLow))
        return false;
    Entry const& entry = All().at(itemGuidLow);
    bool const freeAmmo = entry.kind == Kind::Ration || IsFreeAmmoKind(entry.kind);
    return entry.takeBack || entry.bot != bot ||
        (!freeAmmo && LoanLive() && !LoanLive()(entry.run, bot));
}

// The character logged in: what was given to its earlier Player object died with that object.
inline void ForgetBot(std::uint64_t bot)
{
    auto bit = ByBot().find(bot);
    if (bit == ByBot().end())
        return;
    for (std::uint64_t guid : bit->second)
        All().erase(guid);
    ByBot().erase(bit);
    DirtyBots().erase(bot);
}

} // namespace RunGivenItems
} // namespace TortoiseBots
