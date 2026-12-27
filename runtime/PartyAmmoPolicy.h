#pragma once

// Pure rules for a hired or pool bot under a real player outside a dungeon run: the same best
// level- and weapon-fitting refill as a run, out of combat, under 200 rounds; the player's own
// characters never get free ammunition and say one party line once per 10 minutes instead.
// Core-free; tools/test_party_ammo_policy.cpp exercises it standalone.

#include <cstdint>
#include <string_view>

#include "runtime/RunAmmoPolicy.h"
#include "runtime/policy/fieldkit/FieldKitPolicy.h"

namespace TortoiseBots
{
namespace partyammo
{

inline constexpr std::uint32_t kRefillBelow = 200;
inline constexpr std::uint64_t kRefillCooldownMs = 60 * 1000;
inline constexpr std::uint64_t kNoticeCooldownMs = 10 * 60 * 1000;
inline constexpr std::uint64_t kRealPlayerGraceMs = 120 * 1000;
inline constexpr char const* kLowArrowsText = "I am low on arrows";
inline constexpr char const* kLowBulletsText = "I am low on bullets";
inline constexpr std::uint32_t kStackSize = 200;
inline constexpr std::uint32_t kFallbackStacks = 4;

// Classic class and weapon subclasses (SharedDefines.h), repeated for the standalone test.
inline constexpr std::uint8_t kClassWarrior = 1;
inline constexpr std::uint8_t kClassHunter = 3;
inline constexpr std::uint8_t kClassRogue = 4;
inline constexpr std::uint8_t kClassMage = 8;
inline constexpr std::uint32_t kSubNone = 0;
inline constexpr std::uint32_t kSubBow = 2;
inline constexpr std::uint32_t kSubGun = 3;
inline constexpr std::uint32_t kSubThrown = 16;
inline constexpr std::uint32_t kSubCrossbow = 18;

enum class AmmoKind : std::uint8_t
{
    None = 0,
    Arrow,
    Bullet,
    Thrown,
};

// What a bot's class and ranged weapon need: bow/crossbow take arrows, gun takes bullets; a warrior
// or rogue with no thrown weapon in hand looks for one to pull with, and the durable thrown weapon
// itself is its own ammunition.
inline AmmoKind NeededKind(std::uint8_t classId, std::uint32_t rangedSub, bool hasThrownWeapon)
{
    if (classId == kClassHunter)
    {
        if (rangedSub == kSubGun)
            return AmmoKind::Bullet;
        if (rangedSub == kSubBow || rangedSub == kSubCrossbow)
            return AmmoKind::Arrow;
        return AmmoKind::None;
    }
    if (classId == kClassWarrior || classId == kClassRogue)
    {
        if (rangedSub == kSubGun)
            return AmmoKind::Bullet;
        if (rangedSub == kSubBow || rangedSub == kSubCrossbow)
            return AmmoKind::Arrow;
        if (rangedSub == kSubThrown)
            return AmmoKind::Thrown;
        if (rangedSub == kSubNone && !hasThrownWeapon)
            return AmmoKind::Thrown;
        return AmmoKind::None;
    }
    return AmmoKind::None;
}

inline std::uint32_t BestItemFor(AmmoKind kind, std::uint8_t level, bool foreverCrafted)
{
    if (kind == AmmoKind::Arrow)
        return runammo::BestAmmoForWeapon(runammo::kWeaponSubclassBow, level, foreverCrafted);
    if (kind == AmmoKind::Bullet)
        return runammo::BestAmmoForWeapon(runammo::kWeaponSubclassGun, level, foreverCrafted);
    if (kind == AmmoKind::Thrown)
        return fieldkit::ThrownForLevel(level);
    return 0;
}

// What a player's own character says when low: the word for what its weapon fires. nullptr: a thrown weapon (or
// nothing to fire) needs no sentence.
inline char const* NoticeText(AmmoKind kind)
{
    if (kind == AmmoKind::Arrow)
        return kLowArrowsText;
    if (kind == AmmoKind::Bullet)
        return kLowBulletsText;
    return nullptr;
}

inline bool BelowThreshold(AmmoKind kind, std::uint32_t count)
{
    if (kind == AmmoKind::Thrown)
        return count < 1;
    if (kind == AmmoKind::None)
        return false;
    return count < kRefillBelow;
}

inline std::uint32_t StackBudget(AmmoKind kind)
{
    if (kind == AmmoKind::Arrow || kind == AmmoKind::Bullet)
        return kFallbackStacks * kStackSize;
    return 0;
}

// New full stacks that fit while leaving `reserve` free ordinary-bag slots; 0 reserve keeps the
// four-stack budget. A full bag is left to GiveRunItem's own empty-slot refusal.
inline std::uint32_t StacksAllowed(std::uint32_t freeSlots, std::uint32_t reserve, std::uint32_t wantStacks)
{
    return runammo::NewStacksAllowed(freeSlots, reserve, wantStacks);
}

struct BotFacts
{
    bool bot = false;
    bool pool = false;
    bool hired = false;
    bool owned = false;
    bool masterIsRealPlayer = false;
    bool groupHasRealPlayer = false;
    bool alive = false;
    bool inWorld = false;
    bool inCombat = false;
    bool inBattleground = false;
    bool inLiveRun = false;
    AmmoKind kind = AmmoKind::None;
    std::uint32_t ammoCount = 0;
};

inline bool UnderRealPlayer(BotFacts const& f)
{
    return f.masterIsRealPlayer || f.groupHasRealPlayer;
}

// Who may hold the guarded free stacks at all (also the take-back rule when the relationship ends).
// Death, combat and a live run do not take them back; only leaving the real player or a hire ending does.
inline bool MayHoldFreeAmmo(BotFacts const& f)
{
    return f.bot && !f.owned && UnderRealPlayer(f) && (f.hired || f.pool);
}

enum class Action : std::uint8_t
{
    None = 0,
    Refill,
    Notice,
};

inline Action Decide(BotFacts const& f)
{
    if (!f.bot || !f.alive || !f.inWorld)
        return Action::None;
    if (f.inBattleground || !UnderRealPlayer(f))
        return Action::None;
    // A run refills its own party; a player's own character gets nothing there, so it still says it is low.
    if (f.inLiveRun && !f.owned)
        return Action::None;
    if (!BelowThreshold(f.kind, f.ammoCount))
        return Action::None;
    if (f.owned)
        return NoticeText(f.kind) ? Action::Notice : Action::None;
    if (!(f.hired || f.pool))
        return Action::None;
    if (f.inCombat)
        return Action::None;
    return Action::Refill;
}

inline bool Due(std::uint64_t lastMs, std::uint64_t nowMs, std::uint64_t windowMs)
{
    if (!lastMs || nowMs < lastMs)
        return true;
    return nowMs - lastMs >= windowMs;
}

// A real player who was connected recently (a loading screen, a logout) still counts as the party's real player
// for this grace, so the party stacks are not taken back on a brief absence.
inline bool RealPlayerWithinGrace(std::uint64_t lastSeenMs, std::uint64_t nowMs)
{
    if (!lastSeenMs || nowMs < lastSeenMs)
        return false;
    return nowMs - lastSeenMs < kRealPlayerGraceMs;
}

inline bool NoticeDue(std::uint64_t lastMs, std::uint64_t nowMs)
{
    return Due(lastMs, nowMs, kNoticeCooldownMs);
}

inline bool RefillDue(std::uint64_t lastMs, std::uint64_t nowMs)
{
    return Due(lastMs, nowMs, kRefillCooldownMs);
}

} // namespace partyammo
} // namespace TortoiseBots
