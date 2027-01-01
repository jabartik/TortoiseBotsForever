#pragma once
#include "CombatManager.h"
#include "Map.h"
#include "Player.h"
#include "playerbot/InstanceBoss.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/values/PeriodicDamageAura.h"

namespace ai
{
    inline bool IsLevel60RaidCombat(Player* player)
    {
        return player && player->GetLevel() == 60 && player->IsInWorld() && player->IsInCombat() &&
            player->GetMap()->IsRaid() && !player->GetCombatManager().HasPvPCombat();
    }

    inline bool IsRoutineRaidHealTarget(Player* healer, Unit* target)
    {
        Player* member = target ? target->ToPlayer() : nullptr;
        return member && IsLevel60RaidCombat(healer) && member->IsAlive() && member->IsInWorld() &&
            member->GetMap() == healer->GetMap() &&
            member->getAttackers().empty() && !member->GetCombatManager().HasPvPCombat() &&
            !PlayerbotAI::IsTank(member, false);
    }

    inline bool SkipRaidLightWoundHot(Player* healer, Unit* target)
    {
        if (!target || target->GetHealthPct() <= 85.0f || !IsRoutineRaidHealTarget(healer, target) ||
            !PlayerbotAI::IsHeal(healer))
            return false;
        for (uint32 auraType : kPeriodicDamageAuraTypes)
            if (target->HasAuraType(static_cast<AuraType>(auraType)))
                return false;
        return true;
    }

    inline uint32 RaidBossSwingDamage(Unit* target)
    {
        if (!target || !IsLevel60RaidCombat(target->ToPlayer()))
            return 0;
        uint32 damage = 0;
        for (Unit* attacker : target->getAttackers())
            if (attacker->IsAlive() && attacker->GetVictim() == target && attacker->IsWithinMeleeRange(target) &&
                IsInstanceBoss(attacker->ToCreature()))
            {
                uint32 const swing = (attacker->GetWeaponDamageRange(BASE_ATTACK, MINDAMAGE) +
                    attacker->GetWeaponDamageRange(BASE_ATTACK, MAXDAMAGE)) / 2;
                damage += swing ? Unit::CalcArmorReducedDamage(attacker, target, swing, nullptr, BASE_ATTACK) : 0;
            }
        return damage;
    }

    inline uint32 HealthAfterRaidSwing(uint32 health, uint32 damage)
    {
        return damage >= health ? 0 : health - damage;
    }
}
