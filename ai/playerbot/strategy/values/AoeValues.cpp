
#include "playerbot/playerbot.h"
#include "playerbot/AvoidAoePolicy.h"
#include "AoeValues.h"
#include "playerbot/policy/move/FloorLevelPolicy.h"

#include <algorithm>
#include <unordered_map>

#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/combat/AttackersAoeDensityPolicy.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/strategy/values/ThreatValues.h"
#include "playerbot/InstanceBoss.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "../../../../runtime/RunTrace.h"
#include "host/TbAreaTriggers.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbSpellHelpers.h"
#include "host/TbUnitFacts.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"
#include "../../../../runtime/SpellSchoolImmunePolicy.h"
#include "host/TbGuidKey.h"
#include "AreaTrigger.h"
#include "DynamicObject.h"
#include "GameTime.h"
#include "Group.h"
#include "Map.h"
using namespace ai;

#include <set>

namespace
{
bool SnapAreaPointToFloor(Player* bot, AreaPackPoint& point)
{
    if (bot->IsFlying() || bot->IsInFlight() || bot->GetTransport() ||
        bot->IsInWater() || bot->IsUnderWater() || bot->HasUnitMovementFlag(MOVEMENTFLAG_SWIMMING))
        return true;

    float const refZ = point.z;
    if (WorldPosition::ResolveSameLevelFloorHeight(bot->GetMap(), point.x, point.y, refZ, point.z))
        return true;
    float probedZ = refZ + CONTACT_DISTANCE;
    bot->UpdateAllowedPositionZ(point.x, point.y, probedZ);
    if (!FloorHeightOnSameLevel(refZ, probedZ))
        return false;
    point.z = probedZ;
    return true;
}
}

char const* ai::TankAreaSpellName(uint32 spellId)
{
    switch (spellId)
    {
        case 10: case 6141: case 8427: case 10185: case 10186: case 10187: return "blizzard";
        case 2120: case 2121: case 8422: case 8423: case 10215: case 10216: return "flamestrike";
        case 1510: case 14294: case 14295: return "volley";
        case 5740: case 6219: case 11677: case 11678: return "rain of fire";
        default: return nullptr;
    }
}

bool ai::IsTankAreaSpell(std::string const& spell)
{
    return spell == "blizzard" || spell == "flamestrike" || spell == "volley" || spell == "rain of fire";
}

AreaPackPlan ai::TankAreaPack(PlayerbotAI* ai, SpellInfo const* spell)
{
    if (!spell || !TankAreaSpellName(spell->Id) || !(spell->Targets & TARGET_FLAG_DEST_LOCATION))
        return {};
    return ai->GetAiObjectContext()->GetValue<AreaPackPlan>("tank area pack", std::to_string(spell->Id))->Get();
}

void ai::NoteAreaRefusal(PlayerbotAI* ai, std::string const& spell, char const* reason)
{
    auto& trace = TortoiseBots::RunTraceService::Instance();
    if (trace.Active() && IsTankAreaSpell(spell))
        trace.NoteBotEvent(ai, "AreaRefused", spell, reason);
}

void ai::NoteAreaRefusal(PlayerbotAI* ai, std::string const& spell, AreaPackRefusal reason)
{
    switch (reason)
    {
        case AreaPackRefusal::Count: NoteAreaRefusal(ai, spell, "count"); break;
        case AreaPackRefusal::Control: NoteAreaRefusal(ai, spell, "control"); break;
        case AreaPackRefusal::Idle: NoteAreaRefusal(ai, spell, "idle"); break;
        case AreaPackRefusal::Loose: NoteAreaRefusal(ai, spell, "loose"); break;
        case AreaPackRefusal::Mana: NoteAreaRefusal(ai, spell, "mana"); break;
        case AreaPackRefusal::Reach: NoteAreaRefusal(ai, spell, "reach"); break;
        default: break;
    }
}

void TankAreaPackValue::Refresh()
{
    uint32 const worldMs = GameTime::GetGameTimeMS();
    if (!checked || worldMs != lastWorldMs)
    {
        lastWorldMs = worldMs;
        checked = true;
        value = Calculate();
    }
}

AreaPackPlan TankAreaPackValue::Calculate()
{
    Group* const group = bot->GetGroup();
    if (!group || bot->GetMap()->IsBattlegroundOrArena() || ai->GetState() != BotState::BOT_STATE_COMBAT)
        return {};

    auto const spellId = static_cast<uint32>(std::stoul(qualifier));
    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    bool atTarget = false;
    float radius = 0, reach = 0;
    if (!GuardedAreaOf(spell, atTarget, radius, reach) || !atTarget)
        return {};

    auto const& attackers = context->GetValue<std::list<ObjectGuid>>("attackers")->GetRef();
    if (attackers.size() < kAreaPackMinimum)
        return {};
    if (Unit* target = context->GetValue<Unit*>("current target")->Get())
        if (target->IsAlive() && IsInstanceBoss(target->ToCreature()))
            return {};

    CcGuard ccGuard(ai);
    bool const botLedRun = !TortoiseBots::BotCommands::BotLedRunLeadOfParty(bot).IsEmpty();
    std::unordered_map<Unit*, std::size_t> playerHolds;
    std::vector<Unit*> engaged;
    std::vector<AreaPackUnit> enemies;
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !ai->IsSafe(unit))
            continue;
        Creature* creature = unit->ToCreature();
        if (creature && (IsInstanceBoss(creature) || creature->IsDungeonBoss()))
            return {};
        if (!ccGuard.FightsGroup(unit))
            continue;
        if (!creature || unit->GetCharmerOrOwnerPlayerOrPlayerItself())
            return {};
        Unit* const victim = unit->GetVictim();
        AreaPackHolder hold = AreaPackHolder::Loose;
        if (victim && victim->IsAlive())
        {
            Player* const holder = victim->ToPlayer();
            if (holder && group->IsMember(holder->GetGUID()))
            {
                if (ai->IsTank(holder))
                    hold = AreaPackHolder::Tank;
                else if (!botLedRun && ai->IsRealPlayer(holder) && !ai->IsHeal(holder))
                    ++playerHolds[holder];
            }
            else if (victim->IsPet() && group->IsMember(victim->GetOwnerGUID()))
                hold = AreaPackHolder::Pet;
        }
        bool const damageable = bot->IsValidAttackTarget(unit, spell) &&
            !AoeCountValue::ImmuneToAreaSpell(bot, unit, spell);
        AreaPackHolder packHolder = AreaPackHeld(hold, botLedRun) ? hold : AreaPackHolder::Loose;
        // AiPlayerbot.DungeonRunLooseTrash alone (never the older AoeIgnoresLooseTrash): a loose normal enemy it leaves
        // out of the threat limit is a target of the pack too.
        if (packHolder == AreaPackHolder::Loose && ThreatIgnoresLooseTrash(bot, unit, true, false))
            packHolder = AreaPackHolder::LooseTrash;
        engaged.push_back(unit);
        enemies.push_back({{unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()},
            unit->GetCombatReach(), packHolder, damageable});
    }
    bool hasLivingTank = false;
    for (Player* member : LiveGroupMembers(group))
    {
        if (member->IsAlive() && ai->IsSafe(member) && ai->IsTank(member))
        {
            hasLivingTank = true;
            break;
        }
    }
    if (!UsesTankAreaPack(true, false, hasLivingTank, enemies.size()))
        return {};

    BossLinkedDeathScan const linked = ScanBossLinkedDeath(ai, bot);
    for (std::size_t i = 0; i < enemies.size(); ++i)
    {
        Unit* const unit = engaged[i];
        if (!playerHolds.empty())
        {
            Unit* const victim = unit->GetVictim();
            auto const holder = playerHolds.find(victim);
            if (holder != playerHolds.end() &&
                AreaPackHeld(AreaPackHolder::Player, botLedRun, holder->second, victim->GetHealthPct()))
                enemies[i].holder = AreaPackHolder::Player;
        }
        if (AreaLinkedDeathHeld(linked.active, linked.param, linked.members, TortoiseBots::guid::Key(unit->GetGUID())))
            enemies[i].damageable = false;
    }

    char const* name = TankAreaSpellName(spellId);
    auto const power = AreaPackPowerRefusal(bot->GetPower(POWER_MANA), TbSpellHelpers::PowerCost(spell, bot));
    if (power != AreaPackRefusal::None)
        return {power, {}, 0};

    float minRange = 0, maxRange = 0;
    if (!ai->GetSpellRange(name, &maxRange, &minRange))
        return {AreaPackRefusal::Reach, {}, 0};

    std::vector<AreaPackCircle> control;
    for (std::size_t i = 0; i < linked.members.size(); ++i)
    {
        if (!AreaLinkedDeathHeld(linked.active, linked.param, linked.members, linked.members[i].guid))
            continue;
        Unit* const member = linked.units[i];
        control.push_back({{member->GetPositionX(), member->GetPositionY(), member->GetPositionZ()},
            reach + member->GetCombatReach()});
    }
    auto const& possible = context->GetValue<std::list<ObjectGuid>>("possible targets no los")->GetRef();
    for (ObjectGuid const& guid : possible)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || !ai->IsSafe(unit) ||
            !(unit->HasBreakableByDamageCrowdControlAura() || PossibleAttackTargetsValue::HoldsBreakableCc(ai, unit, bot)))
            continue;
        bool const wanders = CcWanders(unit->IsPolymorphed(), unit->HasAuraType(SPELL_AURA_MOD_CONFUSE));
        control.push_back({{unit->GetPositionX(), unit->GetPositionY(), unit->GetPositionZ()},
            reach + AreaWanderExtraYd(wanders) + unit->GetCombatReach()});
    }

    AreaPackPlan plan = FindAreaPack(enemies, control, radius,
        [&](AreaPackPoint& point)
        {
            if (!SnapAreaPointToFloor(bot, point))
                return false;
            float const distance = bot->GetExactDist(point.x, point.y, point.z);
            return distance >= minRange && distance <= maxRange &&
                bot->IsWithinLOS(point.x, point.y, point.z, LINEOFSIGHT_ALL_CHECKS);
        },
        [&](AreaPackPoint const& point)
        {
            for (auto const& blocked : control)
                if (AreaPackDistance(point, blocked.center) <= blocked.radius &&
                    std::fabs(point.z - blocked.center.z) <= reach)
                    return AreaPackRefusal::Control;
            if (ccGuard.AreaSpellBlockedAt(point.x, point.y, point.z, reach, spell))
                return AreaPackRefusal::Control;
            if (ccGuard.UninvolvedEnemyNear(point.x, point.y, point.z, reach, spell))
                return AreaPackRefusal::Idle;
            return AreaPackRefusal::None;
        });
    if (plan.refusal == AreaPackRefusal::None)
        for (std::size_t i = 0; i < enemies.size(); ++i)
        {
            auto const& enemy = enemies[i];
            if (AreaPackReadsThreat(enemy.holder) && enemy.damageable &&
                SpellHitsUnit(AreaPackDistance(plan.point, enemy.position), plan.point.z - enemy.position.z, radius,
                    enemy.reach))
            {
                Unit* const target = engaged[i];
                Unit* const holder = AreaPackUsesHolderThreat(enemy.holder) ? target->GetVictim() : nullptr;
                plan.threat = std::max(plan.threat, ThreatValue::AreaThreatFor(ai, target, holder));
            }
        }
    return plan;
}


bool AoeCountValue::ImmuneToAreaSpell(Player* bot, Unit* unit, SpellInfo const* spell)
{
    if (!unit || !spell)
        return false;
    bool const immuneToSpell = TbSpellHelpers::IsImmuneToSpell(unit, spell, false, bot);
    bool immuneToSchool = !spell->IsPositive() && TbSpellHelpers::IsImmuneToDamage(unit, spell, bot);
    if (!immuneToSchool && unit->IsCreature() && !spell->IsPositive())
    {
        CreatureTemplate const* const info = static_cast<Creature*>(unit)->GetCreatureTemplate();
        immuneToSchool = info && TortoiseBots::SpellSchoolImmune(static_cast<uint32>(spell->GetSchoolMask()),
            tbhost::CreatureSchoolImmuneMask(info));
    }
    return !ai::CountsForAreaTargets(immuneToSpell, immuneToSchool);
}

uint8 AoeCountValue::CountFor(Player* bot, SpellInfo const* spell)
{
    return static_cast<uint8>(FindMaxDensity(bot, 100.0f, spell).size());
}

std::list<ObjectGuid> AoeCountValue::FindMaxDensity(Player* bot, float range, SpellInfo const* spell)
{
    if (!bot)
        return std::list<ObjectGuid>();

    PlayerbotAI* botAi = PlayerbotAIStorage::Instance().GetAI(bot);
    std::list<ObjectGuid> units = *botAi->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers");

    BossLinkedDeathScan const linked = ScanBossLinkedDeath(botAi, bot);
    if (linked.active)
        units.remove_if([&](ObjectGuid const& guid)
        {
            return AreaLinkedDeathHeld(linked.active, linked.param, linked.members, TortoiseBots::guid::Key(guid));
        });

    // A unit immune to the spell or its school is no target of it.
    if (spell)
    {
        std::list<ObjectGuid> kept;
        for (const ObjectGuid& guid : units)
        {
            Unit* const unit = botAi->GetUnit(guid);
            if (unit && ImmuneToAreaSpell(bot, unit, spell))
                continue;
            kept.push_back(guid);
        }
        units = kept;
    }

    // Dedup, cluster scoring, tie-breaking and result ordering are the pure
    // rules in AttackersAoeDensityPolicy; lookup and distance stay here.
    return FindMaxDensityCluster<ObjectGuid, Unit>(units,
        [botAi](const ObjectGuid& guid) -> Unit*
        {
            return botAi->GetUnit(guid);
        },
        [](Unit* unit, Unit* other)
        {
            return sServerFacade.GetDistance2d(unit, other);
        },
        bot, range, sPlayerbotAIConfig.aoeRadius, sPlayerbotAIConfig.targetPosRecalcDistance);
}

WorldPosition AoePositionValue::Calculate()
{
    std::list<ObjectGuid> group = AoeCountValue::FindMaxDensity(bot);
    if (group.empty())
        return WorldPosition();

    // Note: don't know where these values come from or even used.
    float x1 = 0.0f, y1 = 0.0f, x2 = 0.0f, y2 = 0.0f;
    float zSum = 0.0f;
    uint32 count = 0;
    bool first = true;
    for (std::list<ObjectGuid>::iterator i = group.begin(); i != group.end(); ++i)
    {
        Unit* unit = PlayerbotAIStorage::Instance().GetAI(bot)->GetUnit(*i);
        if (!unit)
            continue;

        if (first || x1 > unit->GetPositionX())
            x1 = unit->GetPositionX();
        if (first || x2 < unit->GetPositionX())
            x2 = unit->GetPositionX();
        if (first || y1 > unit->GetPositionY())
            y1 = unit->GetPositionY();
        if (first || y2 < unit->GetPositionY())
            y2 = unit->GetPositionY();
        zSum += unit->GetPositionZ();
        ++count;
        first = false;
    }

    if (first || count == 0)
        return WorldPosition();

    AreaPackPoint point{(x1 + x2) / 2, (y1 + y2) / 2, zSum / static_cast<float>(count)};
    if (!SnapAreaPointToFloor(bot, point))
        return WorldPosition();
    return WorldPosition(bot->GetMapId(), point.x, point.y, point.z, 0);
}

uint8 AoeCountValue::Calculate()
{
    return FindMaxDensity(bot).size();
}

bool HasAreaDebuffValue::Calculate()
{
    bool const forDodge = qualifier == "self target for area dodge";
    Unit* checkTarget = forDodge ? bot : GetTarget();
    if (!checkTarget)
        return false;

    std::list<ObjectGuid> nearestDynObjects = *context->GetValue<std::list<ObjectGuid> >("nearest dynamic objects no los");
    if (!nearestDynObjects.empty())
    {
        for (std::list<ObjectGuid>::iterator i = nearestDynObjects.begin(); i != nearestDynObjects.end(); ++i)
        {
            DynamicObject* go = checkTarget->GetMap()->GetDynamicObject(*i);
            if (!go || (forDodge && TortoiseBots::aoe::MaraudonTankPoisonExempt(bot, go->GetSpellId())))
                continue;

            // A seek_aura row's cloud is no debuff to step out of: the raid stands in it for the poison.
            if (IsSoughtCloudFor(ai, bot, go))
                continue;

            SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(go->GetSpellId(), DIFFICULTY_NONE);
            if (!spellProto)
                continue;

            uint8 effIdx = TortoiseBots::hazards::DynamicObjectEffectIndex(go);
            // The legacy 3-slot view: an effect past the third is not a positive effect to it.
            if (effIdx < 3 && effIdx < spellProto->GetEffects().size() && spellProto->IsPositiveEffect(effIdx))
                continue;

            if (checkTarget->HasAura(go->GetSpellId(), go->GetCasterGUID()))
                return true;
        }
    }

    // A live ground ring's mark (a CREATE_AREATRIGGER effect, e.g. Flamestrike
    // 8422): no DynamicObject carries it, so the aura of the ring's own spell
    // from the ring's caster counts the same way. (No seek_aura exemption:
    // no listed seek cloud is an area trigger today.)
    std::list<ObjectGuid> nearestRings = *context->GetValue<std::list<ObjectGuid> >("nearest area triggers no los");
    for (std::list<ObjectGuid>::iterator i = nearestRings.begin(); i != nearestRings.end(); ++i)
    {
        TortoiseBots::hazards::LiveAreaTrigger info;
        if (!TortoiseBots::hazards::AreaTriggerInfo(bot, *i, info))
            continue;
        SpellInfo const* spellProto = sSpellMgr->GetSpellInfo(info.spellId, DIFFICULTY_NONE);
        if (!spellProto)
            continue;
        bool hurting = false;
        for (size_t e = 0, n = std::min<size_t>(3, spellProto->GetEffects().size()); e < n; ++e)
        {
            SpellEffectInfo const& eff = spellProto->GetEffects()[e];
            if (DamagingAreaTriggerEffect(int(eff.Effect), int(eff.ApplyAuraName),
                    spellProto->IsPositiveEffect(uint8(e))))
            {
                hurting = true;
                break;
            }
        }
        if (!hurting)
            continue;
        // Any caster: the ticking aura's caster guid need not match the ring's
        // (the splash and the ring apply it independently).
        if (checkTarget->HasAura(info.spellId))
            return true;
    }

    return false;
}
