#pragma once

#include <cstdint>

// Protection paladin strike slot (Forever): Hammer of the Righteous is the
// class-line holy threat button, Holy Strike the fallback a bot casts until the
// class line teaches the hammer. The hammer row is offered while the spell
// resolves and is off cooldown, the target stands in melee and mana is at or
// above the low-mana floor. Everything else (range, power, state) belongs to
// the action's own cast check: asking it again here kept the row from being
// offered at all, so a tank in melee never had the hammer as a candidate.
//
// No core includes: the trigger translates the game state into these inputs.
namespace TortoiseBots
{
namespace protstrike
{

struct HammerRowInput
{
    bool resolvable = false; // the spell name resolves for this bot and is off cooldown
    bool inMelee = false;    // the current target is within melee reach
    uint8_t manaPct = 0;
    uint32_t manaFloor = 0;  // AiPlayerbot.LowMana
};

inline bool OffersHammer(HammerRowInput const& in)
{
    return in.resolvable && in.inMelee && in.manaPct >= in.manaFloor;
}

// Holy Strike is the same slot's fallback and starts the same client cooldown
// category, so it covers the slot only until the class line teaches the
// hammer. Once the hammer is known the fallback must refuse outright: at a
// moment the hammer row is dark (mana under the floor, target out of reach)
// a ready Holy Strike would otherwise take the category cooldown, and the
// hammer would still be waiting when that moment passes.
inline bool OffersHolyStrikeFallback(bool knowsHammer, bool resolvable)
{
    return !knowsHammer && resolvable;
}

// Swift Judgement is the tank's second taunt. With Seal of Fury up it unleashes Judgement of Fury (the core gives
// 1310994 the Judgement script) on its own 60 sec cooldown; it does not reset Judgement. So with that Seal it is kept
// for a lost enemy Judgement cannot answer and is never a damage button.
struct SwiftTauntInput
{
    bool furySealUp = false;
    bool judgementOnCooldown = false;
    bool enemyTauntable = false; // a creature with a threat list: a taunt does nothing on a player
    bool enemyOnTank = false;    // it already attacks the paladin
    bool tauntUp = false;        // the paladin's taunt is still on it (the enemy turns a moment later)
};

inline bool OffersSwiftTaunt(SwiftTauntInput const& in)
{
    return in.furySealUp && in.judgementOnCooldown && in.enemyTauntable && !in.enemyOnTank && !in.tauntUp;
}

} // namespace protstrike
} // namespace TortoiseBots
