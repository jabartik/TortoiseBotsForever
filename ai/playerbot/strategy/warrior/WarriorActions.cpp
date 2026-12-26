
#include "playerbot/playerbot.h"
#include "WarriorActions.h"
#include "host/TbSpellHelpers.h"

using namespace ai;

bool ai::CanSpendRageBeforeShieldBash(PlayerbotAI* ai, std::string const& spender)
{
    Player* const bot = ai->GetBot();
    AiObjectContext* const context = ai->GetAiObjectContext();
    uint32 const bashId = context->GetValue<uint32>("spell id", "shield bash")->Get();
    if (!bashId || !bot->HasSpell(bashId) || !sServerFacade.IsSpellReady(bot, bashId))
        return true;

    Item const* const offHand = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_OFFHAND);
    if (!offHand || offHand->GetTemplate()->GetInventoryType() != INVTYPE_SHIELD)
        return true;

    Unit* const target = context->GetValue<Unit*>("interrupt target", "shield bash")->Get();
    if (!target)
        return true;

    // The target pick can be cached after the cast ends or the caster moves away.
    bool const canStopCast = target->IsAlive() && bot->IsWithinMeleeRange(target) &&
        ai->IsInterruptableSpellCasting(target, "shield bash", true);
    uint32 const spenderId = context->GetValue<uint32>("spell id", spender)->Get();
    return CanSpendRageWithShieldBash(canStopCast, bot->GetPower(POWER_RAGE),
        TbSpellHelpers::PowerCost(sSpellMgr->GetSpellInfo(spenderId, DIFFICULTY_NONE), bot),
        TbSpellHelpers::PowerCost(sSpellMgr->GetSpellInfo(bashId, DIFFICULTY_NONE), bot));
}
