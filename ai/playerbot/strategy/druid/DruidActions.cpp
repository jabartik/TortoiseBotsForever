#include "playerbot/playerbot.h"
#include "Player.h"
#include "host/TbRaidCombatHealing.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "DruidActions.h"
#include "host/TbSpellHelpers.h"
#include "playerbot/policy/combat/InterruptTargetPolicy.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/values/LastMovementValue.h"   // #1317: the run's clock

using namespace ai;

bool CastReviveAction::isUseful()
{
    uint32 const spellId = AI_VALUE2(uint32, "spell id", "revive");
    SpellInfo const* const spell = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
    return spell && uint32(bot->GetPower(POWER_MANA)) >= TbSpellHelpers::PowerCost(spell, bot) &&
        ResurrectPartyMemberAction::isUseful();
}

bool CastCasterFormAction::Execute(Event& event)
{
    ai->RemoveShapeshift();
    return true;
}

bool CastSoloPackTravelFormAction::isUseful()
{
    LastMovement& lastMovement = AI_VALUE(LastMovement&, "last movement");
    return SoloPackTravelFormAllowed(ai->HasSpell("travel form"), bot->IsOutdoors(), ai->HasAura("travel form", bot),
               lastMovement.soloFlee.travelFormMs, WorldTimer::getMSTime()) &&
           CastTravelFormAction::isUseful();
}

bool CastSoloPackTravelFormAction::Execute(Event& event)
{
    if (!CastTravelFormAction::Execute(event))
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    AI_VALUE(LastMovement&, "last movement").soloFlee.travelFormMs = nowMs ? nowMs : 1;
    return true;
}

Unit* ai::FindRejuvenationSpreadTarget(PlayerbotAI* ai, Player* bot, bool allowLightWoundFallback)
{
    if (!ai || !bot)
        return nullptr;
    Group* group = bot->GetGroup();
    if (!group)
        return nullptr;
    float maxRange = 0.0f;
    if (!ai->GetSpellRange("rejuvenation", &maxRange))
        return nullptr;
    Unit* best = nullptr;
    Unit* lightWound = nullptr;
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member || member == bot || !sServerFacade.IsAlive(member))
            continue;
        if (member->GetMapId() != bot->GetMapId() || !member->isGMVisible())
            continue;
        float const health = member->GetHealthPct();
        if (health >= sPlayerbotAIConfig.almostFullHealth)
            continue;
        bool const skipHot = SkipRaidLightWoundHot(bot, member);
        if (skipHot && !allowLightWoundFallback)
            continue;
        if (ai->HasMyAura("rejuvenation", member))
            continue;
        // The almost-full tier's mana rule (HealReservePolicy.h through HealTopUpAllowedFor): a live heal_reserve row
        // keeps the reserve back outside its release window, tanks and the boss's victim excepted.
        if (!HealTopUpAllowedFor(ai, bot, member))
            continue;
        if (bot->GetDistance(member) > maxRange) // 3D, combat reach removed: the cast's own range test
            continue;
        if (!bot->IsWithinLOSInMap(member))
            continue;
        if (skipHot)
        {
            if (!lightWound || health < lightWound->GetHealthPct())
                lightWound = member;
        }
        else if (!best || health < best->GetHealthPct())
            best = member;
    }
    return best ? best : lightWound;
}

Unit* CastRejuvenationSpreadAction::GetTarget()
{
    // The engine clears the order flag between checking usefulness and resolving the cast target.
    return FindRejuvenationSpreadTarget(ai, bot, true);
}

bool CastRejuvenationSpreadAction::isUseful()
{
    Unit* target = GetTarget();
    if (!target)
        return false;
    // The almost-full tier is a mana-gated top-up tier (HealReservePolicy.h): no healer
    // HoTs below medium mana, or below a live heal_reserve row's percent outside its
    // release window, and never double-blanket one target.
    if (!HealTopUpAllowedFor(ai, bot, target))
        return false;
    return CastHealingSpellAction::isUseful();
}

uint32_t ai::BearKeptBashRage(PlayerbotAI* ai)
{
    Player* const bot = ai->GetBot();
    AiObjectContext* const context = ai->GetAiObjectContext();
    if (!ai->HasStrategy("cc", BotState::BOT_STATE_COMBAT))
        return 0;
    uint32 const spellId = context->GetValue<uint32>("spell id", "bash")->Get();
    if (!spellId || !sServerFacade.IsSpellReady(bot, spellId))
        return 0;
    for (ObjectGuid const& guid : context->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        Unit* const unit = ai->GetUnit(guid);
        Creature* const mob = unit ? unit->ToCreature() : nullptr;
        if (mob && mob->IsAlive() && mob->GetPowerType() == POWER_MANA && mob->GetMaxPower(POWER_MANA) > 0 &&
            !mob->isWorldBoss() && !ai::DungeonPlanSnapshot()->IsBossEntry(mob->GetMapId(), mob->GetEntry()))
            return kBearBashRage;
    }
    return 0;
}

bool CastBashOnCastingEnemyAction::Execute(Event& event)
{
    // The cast ends the pick (Bash goes on cooldown), so the enemy is read first.
    Unit* const target = GetTarget();
    if (!target)
        return false;
    ObjectGuid const guid = target->GetGUID();
    if (!CastSpellAction::Execute(event))
        return false;
    // One stopper a cast.
    if (bot->GetGroup())
        BuffClaimRegistry::Claim(bot->GetGUID(), guid, InterruptClaimKey());
    return true;
}
