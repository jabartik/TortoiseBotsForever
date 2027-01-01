#pragma once
#include "host/TbSpellHelpers.h"
#include "Group.h"
#include "Map.h"

namespace ai
{
inline bool WarlockEndgameDps(PlayerbotAI* ai, Unit* target, bool raidOnly = false)
{
    Player* bot = ai->GetBot();
    constexpr auto state = BotState::BOT_STATE_NON_COMBAT;
    return bot->GetClass() == CLASS_WARLOCK && bot->GetLevel() >= 60 && !PlayerbotAI::IsTank(bot) &&
        (ai->HasStrategy("demonology", state) || ai->HasStrategy("destruction", state)) &&
        (!raidOnly || (bot->GetGroup() && bot->GetGroup()->isRaidGroup()) || (bot->FindMap() && bot->FindMap()->IsRaid())) &&
        !(target && target->GetCharmerOrOwnerPlayerOrPlayerItself()) && !ai->IsInPvp();
}

inline bool WarlockTapKeepsHealthFloor(PlayerbotAI* ai)
{
    Player* bot = ai->GetBot();
    uint32 const spellId = ai->GetAiObjectContext()->GetValue<uint32>("spell id", "life tap")->Get();
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info)
        return false;
    // Forever's dummy effect can spend health even when the power record prices the cast at zero.
    int64 const shadowPower = bot->SpellBaseDamageBonusDone(info->GetSchoolMask());
    uint64 const cost = std::max<int64>(TbSpellHelpers::PowerCost(info, bot),
        int64(info->GetEffect(EFFECT_0).CalcValue(bot)) + std::max<int64>(0, shadowPower));
    return bot->GetHealth() >= cost + (bot->GetMaxHealth() + 1) / 2;
}
}
