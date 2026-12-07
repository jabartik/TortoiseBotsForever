#pragma once

#include <cstdint>

namespace ai
{
    // How long the engine may sit in combat state with no fight before it
    // leaves: long enough to bridge a real pull's quiet seconds (ranged
    // opener flight, CC landing, target switching, pet still walking in),
    // short enough that a wedged bot is back travelling within a minute.
    constexpr std::uint32_t COMBAT_IDLE_EXIT_SECONDS = 30;

    // Facts about one held order target, read off the world by the glue.
    struct CombatOrderFacts
    {
        // Target resolves, is alive, and is hostile to the bot.
        bool liveHostile = false;
        // Target is really fighting: victim/threat on the bot, its pet, or
        // a groupmate, or it is the bot's explicit attack order still being
        // walked to (in range, bot moving).
        bool engaged = false;
    };

    // An order holds combat only while it is a live hostile AND engaged. A
    // stale order on a far, idle, unreachable or evading mob stops vetoing
    // combat end; the idle clock below then releases the engine.
    inline bool CombatOrderHolds(bool liveHostile, bool engaged)
    {
        return liveHostile && engaged;
    }

    inline bool CombatIdleExitDue(bool coreInCombat, bool hasAttackers,
        bool orderHolds, std::uint32_t idleSeconds)
    {
        if (coreInCombat || hasAttackers || orderHolds)
            return false;
        return idleSeconds >= COMBAT_IDLE_EXIT_SECONDS;
    }

    // How long the core combat flag may stand with the engine already out of
    // combat and nothing fighting the bot before DoNextAction ends it: long
    // enough for an opener's flight or a fresh aggro to show as a victim,
    // short enough that travel and host orders stop waiting on a lie.
    constexpr std::uint32_t STALE_COMBAT_FLAG_DROP_SECONDS = 15;

    // The engine leaves combat when nothing holds it, but the core flag comes
    // from combat references and can outlive the fight: a mob that only holds
    // the bot on its threat list, or one fighting the bot's totem. Every
    // IsInCombat waiter (travel, host orders, movement) then parks the bot.
    // Dungeons, battlegrounds and duels keep their own combat rules and are
    // never dropped here.
    inline bool StaleCombatFlagDropDue(bool coreInCombat, bool engineInCombat,
        bool realFight, bool combatHeld, std::uint32_t staleSeconds)
    {
        if (!coreInCombat || engineInCombat || realFight || combatHeld)
            return false;
        return staleSeconds >= STALE_COMBAT_FLAG_DROP_SECONDS;
    }
}
