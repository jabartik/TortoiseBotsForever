#pragma once

// Core-free rules of the party chat lines: the audience, the healer and mana-user drink calls, the ready line, the
// death line and its raiser test, the quest/key-item loot rule, and the handout spacing. The host part
// (host/TbHostPartyChat.cpp) only translates game state into these plain inputs, so the rules stay testable without
// a server (forever/tools/test_party_chat_pure.cpp).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace partychat
{
namespace pure
{

enum class LineKind : std::uint8_t
{
    HealerDrink = 0,
    HealerOutOfMana,
    HealerReady,
    OtherManaDrink,
    DeathDown,
    DeathNobody,
    LootQuestItem,
    MissingWater,
    Count
};

inline constexpr std::size_t kLineKindCount = static_cast<std::size_t>(LineKind::Count);

inline constexpr std::int64_t kBotCooldownMs = 60000;
inline constexpr std::int64_t kHandoutRepeatSec = 60;
inline constexpr std::int64_t kLootLineRepeatSec = 60;
inline constexpr std::int64_t kLeftForPlayerSec = 60;
inline constexpr std::uint8_t kHealerDrinkManaPct = 30;
inline constexpr std::uint8_t kHealerCombatManaPct = 10;
inline constexpr std::uint8_t kReadyManaPct = 80;
inline constexpr float kPlayerNearYd = 30.0f;
inline constexpr float kPlayerLootYd = 60.0f;
inline constexpr std::uint32_t kRaidMaxPartyMembers = 5;

inline bool IsHealerLine(LineKind kind)
{
    return kind == LineKind::HealerDrink || kind == LineKind::HealerOutOfMana || kind == LineKind::HealerReady;
}

struct GroupFacts
{
    bool hasRealPlayer = false;
    bool raid = false;
    std::uint32_t members = 0;
};

// Only a party with a real player in it hears anything; never a group of bots alone. A raid with more than five
// members hears only the healers' lines.
inline bool LineAllowed(GroupFacts const& group, LineKind kind)
{
    if (!group.hasRealPlayer)
        return false;
    if (group.raid && group.members > kRaidMaxPartyMembers && !IsHealerLine(kind))
        return false;
    return true;
}

struct BotLog
{
    std::array<std::int64_t, kLineKindCount> lastMs;
    BotLog() { lastMs.fill(-1); }
};

inline bool CooldownElapsed(std::int64_t lastMs, std::int64_t nowMs)
{
    return lastMs < 0 || nowMs - lastMs >= kBotCooldownMs;
}

inline void Stamp(BotLog& log, LineKind kind, std::int64_t nowMs)
{
    log.lastMs[static_cast<std::size_t>(kind)] = nowMs;
}

// What the healers of one party or raid said last: the kind's time and speaker.
struct GroupLog
{
    BotLog said;
    std::array<std::uint64_t, kLineKindCount> speaker{};
};

// One limit for all healers of a party or raid: a kind of healer line said by one is not said again by another within
// the single-bot window. The kinds do not block each other, and the same healer is bound by his own log only.
inline bool GroupLineFree(GroupLog const& log, LineKind kind, std::uint64_t botGuid, std::int64_t nowMs)
{
    std::size_t const i = static_cast<std::size_t>(kind);
    return !IsHealerLine(kind) || log.speaker[i] == botGuid || CooldownElapsed(log.said.lastMs[i], nowMs);
}

inline void NoteGroupLine(GroupLog& log, LineKind kind, std::uint64_t botGuid, std::int64_t nowMs)
{
    Stamp(log.said, kind, nowMs);
    log.speaker[static_cast<std::size_t>(kind)] = botGuid;
}

// The order the members are asked in one world tick. In a raid the healers' shared limit goes to the one who needs it
// most: the lowest mana first (equal mana keeps the member order). A party keeps its member order.
template <class Member, class ManaOf>
inline void OrderByNeed(std::vector<Member>& members, GroupFacts const& group, ManaOf manaOf)
{
    if (!group.raid || group.members <= kRaidMaxPartyMembers)
        return;
    std::stable_sort(members.begin(), members.end(),
        [&manaOf](Member const& a, Member const& b) { return manaOf(a) < manaOf(b); });
}

// One line per bot per 60 s. The times are seconds, the unit of time(0) and of the handout/loot actions.
inline bool RepeatLineDue(std::int64_t lastSec, std::int64_t nowSec, std::int64_t repeatSec)
{
    return lastSec < 0 || nowSec - lastSec >= repeatSec;
}

inline bool HandoutLineDue(std::int64_t lastSec, std::int64_t nowSec)
{
    return RepeatLineDue(lastSec, nowSec, kHandoutRepeatSec);
}

inline bool LootLineDue(std::int64_t lastSec, std::int64_t nowSec)
{
    return RepeatLineDue(lastSec, nowSec, kLootLineRepeatSec);
}

inline bool LeftForPlayerActive(std::int64_t leftSec, std::int64_t nowSec)
{
    return nowSec - leftSec < kLeftForPlayerSec;
}

inline bool LeftForPlayerDue(std::int64_t leftSec, std::int64_t nowSec)
{
    return nowSec - leftSec >= kLeftForPlayerSec;
}

struct DrinkFacts
{
    bool alive = false;
    bool usesMana = false;
    bool healer = false;
    bool inCombat = false;
    bool drinkingNow = false;
    bool wasDrinking = false;
    bool playerDrinkingBeside = false;
    bool playerFarOrMovingAway = false;
    std::uint8_t manaPct = 100;
};

enum class DrinkVerdict : std::uint8_t { None, HealerDrink, HealerOutOfMana, OtherManaDrink };

inline LineKind VerbalKind(DrinkVerdict verdict)
{
    switch (verdict)
    {
        case DrinkVerdict::HealerDrink: return LineKind::HealerDrink;
        case DrinkVerdict::HealerOutOfMana: return LineKind::HealerOutOfMana;
        case DrinkVerdict::OtherManaDrink: return LineKind::OtherManaDrink;
        default: return LineKind::Count;
    }
}

inline DrinkVerdict DecideDrink(DrinkFacts const& f, GroupFacts const& group, BotLog const& log, std::int64_t nowMs)
{
    if (!f.alive || !f.usesMana || !group.hasRealPlayer)
        return DrinkVerdict::None;
    if (f.healer)
    {
        if (f.inCombat)
        {
            if (f.manaPct < kHealerCombatManaPct && LineAllowed(group, LineKind::HealerOutOfMana) &&
                CooldownElapsed(log.lastMs[static_cast<std::size_t>(LineKind::HealerOutOfMana)], nowMs))
                return DrinkVerdict::HealerOutOfMana;
            return DrinkVerdict::None;
        }
        if (f.drinkingNow && !f.wasDrinking && f.manaPct < kHealerDrinkManaPct && !f.playerDrinkingBeside &&
            LineAllowed(group, LineKind::HealerDrink) &&
            CooldownElapsed(log.lastMs[static_cast<std::size_t>(LineKind::HealerDrink)], nowMs))
            return DrinkVerdict::HealerDrink;
        return DrinkVerdict::None;
    }
    if (f.inCombat || !f.drinkingNow || f.wasDrinking || f.manaPct >= kHealerDrinkManaPct || f.playerDrinkingBeside ||
        !f.playerFarOrMovingAway || !LineAllowed(group, LineKind::OtherManaDrink) ||
        !CooldownElapsed(log.lastMs[static_cast<std::size_t>(LineKind::OtherManaDrink)], nowMs))
        return DrinkVerdict::None;
    return DrinkVerdict::OtherManaDrink;
}

struct ReadyState
{
    // Healer bots that have said their out-of-combat drink line, oldest first.
    std::vector<std::uint64_t> spoken;
};

inline void NoteHealerSpoke(ReadyState& state, std::uint64_t botGuid)
{
    if (botGuid == 0)
        return;
    if (std::find(state.spoken.begin(), state.spoken.end(), botGuid) == state.spoken.end())
        state.spoken.push_back(botGuid);
}

struct ReadyReading
{
    std::uint64_t guid = 0;
    bool presentAlive = false;
    std::uint8_t manaPct = 100;
};

// Returns the speaker's guid when every tracked healer still in the party is alive and over 80% mana; clears the
// tracked list then. A tracked healer that left the party or died drops out. 0: no line. While another healer's
// "Ready." holds the group's window, the list is kept and the line comes when the window ends.
inline std::uint64_t ConsumeReady(ReadyState& state, std::vector<ReadyReading> const& readings,
    GroupLog const& said = GroupLog(), std::int64_t nowMs = 0)
{
    if (state.spoken.empty())
        return 0;
    std::vector<std::uint64_t> kept;
    for (std::uint64_t guid : state.spoken)
    {
        auto const it = std::find_if(readings.begin(), readings.end(),
            [guid](ReadyReading const& reading) { return reading.guid == guid; });
        if (it == readings.end() || !it->presentAlive)
            continue;
        kept.push_back(guid);
    }
    state.spoken.swap(kept);
    if (state.spoken.empty())
        return 0;
    for (std::uint64_t guid : state.spoken)
    {
        auto const it = std::find_if(readings.begin(), readings.end(),
            [guid](ReadyReading const& reading) { return reading.guid == guid; });
        if (it == readings.end() || it->manaPct <= kReadyManaPct)
            return 0;
    }
    std::uint64_t const speaker = state.spoken.back();
    if (!GroupLineFree(said, LineKind::HealerReady, speaker, nowMs))
        return 0;
    state.spoken.clear();
    return speaker;
}

struct DeathMember
{
    std::uint64_t guid = 0;
    bool bot = false;
    bool alive = false;
    bool sameMap = false;
    bool canRaise = false;
    bool healer = false;
};

enum class DeathVerdict : std::uint8_t { None, DownLine, NobodyLine };

// Core-free copy of the class ids of the four raising classes (checked against the core in TbHostPartyChat.cpp).
inline constexpr std::uint8_t kClassPaladin = 2;
inline constexpr std::uint8_t kClassPriest = 5;
inline constexpr std::uint8_t kClassShaman = 7;
inline constexpr std::uint8_t kClassDruid = 11;

inline char const* RaiseSpellForClass(std::uint8_t classId)
{
    switch (classId)
    {
        case kClassPriest: return "resurrection";
        case kClassPaladin: return "redemption";
        case kClassShaman: return "ancestral spirit";
        case kClassDruid: return "revive";
        default: return nullptr;
    }
}

struct DeathDecision
{
    DeathVerdict verdict = DeathVerdict::None;
    std::uint64_t speaker = 0;
};

// The raiser test is the run's own: a living member of the party on the dead member's map that knows its
// out-of-combat resurrection (h3::MemberKnowsOocResurrection). A living bot raiser speaks, a healer first. If only
// a real player can raise, no bot promises a raise and nobody says nobody can. With no living raiser at all, one
// living bot says so.
inline DeathDecision DecideDeath(GroupFacts const& group, std::vector<DeathMember> const& members, std::uint64_t victimGuid)
{
    DeathDecision decision;
    bool anyCanRaise = false;
    std::uint64_t botRaiser = 0;
    bool botRaiserHealer = false;
    std::uint64_t firstBot = 0;
    for (DeathMember const& m : members)
    {
        if (!m.alive || m.guid == victimGuid || !m.sameMap)
            continue;
        if (m.bot && firstBot == 0)
            firstBot = m.guid;
        if (!m.canRaise)
            continue;
        anyCanRaise = true;
        if (m.bot && (botRaiser == 0 || (m.healer && !botRaiserHealer)))
        {
            botRaiser = m.guid;
            botRaiserHealer = m.healer;
        }
    }
    if (botRaiser != 0)
    {
        if (!LineAllowed(group, LineKind::DeathDown))
            return decision;
        decision.verdict = DeathVerdict::DownLine;
        decision.speaker = botRaiser;
        return decision;
    }
    if (anyCanRaise || firstBot == 0 || !LineAllowed(group, LineKind::DeathNobody))
        return decision;
    decision.verdict = DeathVerdict::NobodyLine;
    decision.speaker = firstBot;
    return decision;
}

// Once per death: true on the first sight of a dead member, false while the same member stays dead, true again
// after it has been alive and dies again.
struct DeathTracker
{
    std::vector<std::uint64_t> dead;
    bool NewDeath(std::uint64_t guid, bool alive)
    {
        auto const it = std::find(dead.begin(), dead.end(), guid);
        if (alive)
        {
            if (it != dead.end())
                dead.erase(it);
            return false;
        }
        if (it != dead.end())
            return false;
        dead.push_back(guid);
        return true;
    }
};

enum class LootVerdict : std::uint8_t { TakeSilently, LeaveForPlayer, TakeAndTell };

struct LootFacts
{
    GroupFacts group;
    bool itemStartsOrServesQuestOrKey = false;
    bool explicitOrder = false;     // a player's or a dungeon run's loot order: always takes it
    bool wonItem = false;           // this bot won the roll: never left behind
    bool personalCopy = false;      // free-for-all copy: taking the bot's own takes nothing from the player
    bool leftForPlayerExpired = false; // already left 60 s for a player: take it now and say so
};

inline LootVerdict DecideQuestLoot(LootFacts const& facts, bool realPlayerNearCouldTake)
{
    if (!facts.itemStartsOrServesQuestOrKey || !facts.group.hasRealPlayer)
        return LootVerdict::TakeSilently;
    if (facts.explicitOrder || facts.wonItem || facts.personalCopy)
        return LootVerdict::TakeSilently;
    if (!LineAllowed(facts.group, LineKind::LootQuestItem))
        return LootVerdict::TakeSilently;
    if (facts.leftForPlayerExpired)
        return LootVerdict::TakeAndTell;
    return realPlayerNearCouldTake ? LootVerdict::LeaveForPlayer : LootVerdict::TakeAndTell;
}

} // namespace pure
} // namespace partychat
} // namespace TortoiseBots
