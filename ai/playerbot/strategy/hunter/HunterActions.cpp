
#include "playerbot/playerbot.h"
#include "Config.h"
#include "Map.h"
#include "host/TbBackpackSlots.h"
#include "host/run/TbRunPlan.h"
#include "Pet.h"
#include "ThreatManager.h"
#include "playerbot/strategy/actions/GenericActions.h"
#include "playerbot/strategy/actions/HunterRangedTelemetry.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/HunterKitePolicy.h"
#include "playerbot/LedgeHoldGlue.h"
#include "HunterActions.h"
#include "HunterValues.h"
#include "../generic/ClassChoicePolicy.h"
#include "../../../../runtime/PetRevivePolicy.h"
#include "../../../../runtime/PlayerbotAIStorage.h"
#include "host/TbFeignDeath.h"
#include "host/TbLiveKeys.h"

#include <string>

#include <algorithm>
#include <array>
#include <iterator>
#include <optional>

using namespace ai;

namespace
{
// TortoiseBots.Run.HunterStepOutRealRange / HunterStuckMelee, and TortoiseBots.Player.HunterDeadZone for a group a
// player leads: the keys are asked first; all off, no map, run or group is read.
static bool HunterRunKeyOn(Player* bot, char const* key)
{
    // Read at config load with the other live keys.
    bool const keyOn = std::string(key) == "TortoiseBots.Run.HunterStuckMelee"
        ? tbhost::livekeys::Get().hunterStuckMelee
        : tbhost::livekeys::Get().hunterStepOutRealRange;
    bool const playerKeyOn = tbhost::livekeys::Get().playerHunterDeadZone;
    if (!keyOn && !playerKeyOn)
        return false;
    if (!bot || !bot->IsInWorld() || !bot->GetMap())
        return false;
    Map* const map = bot->GetMap();
    bool const botLed = keyOn && TortoiseBots::run::RunRoleOf(bot) == ai::OwnerRunRole::BotLed;
    PlayerbotAI* const botAi = playerKeyOn ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    return HunterStepOutKeyAllowed(keyOn, map->IsDungeon(), map->IsRaid(), botLed,
        playerKeyOn, botAi && botAi->InPlayerLedDungeon());
}

// Mirror the order in CanMove so overlapping states name the same blocker.
char const* HunterStepOutBlockedReason(PlayerbotAI* ai, Player* bot)
{
    if (ai->PartyReclaimHeld())
        return "reclaim_hold";
    if (sPlayerbotAIConfig.dungeonReviveHoldYd > 0.0f && ai->ReturnHeld())
        return "run_return_hold";
    if (sServerFacade.IsFrozen(bot))
        return "frozen";
    if (sServerFacade.IsInRoots(bot))
        return "rooted";
    if (sServerFacade.IsFeared(bot))
        return "feared";
    if (sServerFacade.IsCharmed(bot))
        return "charmed";
    if (bot->HasUnitState(UNIT_STATE_STUNNED))
        return "stunned";
    if (bot->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION))
        return "spirit_of_redemption";
    if (bot->IsPolymorphed())
        return "polymorphed";
    if (bot->IsInFlight())
        return "in_flight";
    if (sServerFacade.UnitIsDead(bot) && !bot->HasPlayerFlag(PLAYER_FLAGS_GHOST))
        return "dead";
    if (bot->IsBeingTeleported())
        return "teleporting";
    if (bot->HasUnitState(UNIT_STAT_CAN_NOT_REACT_OR_LOST_CONTROL))
        return "lost_control";
    if (ai->IsJumping())
        return "jumping";
    if (bot->IsFalling())
        return "falling";
#if defined(CMANGOS) || defined(MANGOS)
    if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FLIGHT_MOTION_TYPE)
        return "flight_motion";
#endif
    return "unknown";
}
}

bool ai::HunterStepOutRealRangeEnabled(Player* bot)
{
    return HunterRunKeyOn(bot, "TortoiseBots.Run.HunterStepOutRealRange");
}

bool ai::HunterStuckMeleeEnabled(Player* bot)
{
    return HunterRunKeyOn(bot, "TortoiseBots.Run.HunterStuckMelee");
}

// In a group a player leads, his orders come first, and a mob on the hunter stays with the kite rows: in both cases
// the two cures move nothing. Always false in a bot-led run.
bool ai::HunterPlayerStepStandsBack(PlayerbotAI* ai, Unit* target)
{
    return ai->InPlayerLedDungeon() &&
        (target->GetVictim() == ai->GetBot() || ai->HasStrategy("stay", ai->GetState()) ||
         ai->HasStrategy("hold position", ai->GetState()) || StandPullPlayerOrdered(ai, target));
}

bool ai::HunterStuckMeleeActive(PlayerbotAI* ai, Unit* target)
{
    if (!ai || !target)
        return false;
    Player* const bot = ai->GetBot();
    if (!bot || !bot->IsAlive() || !ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT))
        return false;
    if (!HunterStuckMeleeEnabled(bot))
        return false;
    if (!sServerFacade.IsAlive(target) || !target->IsInCombat())
        return false;
    // Never swing at a crowd-controlled creature: bot->Attack below bypasses AttackAction's own CC skip.
    if (FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target))
        return false;
    // The target is already in the fight, held by the tank or another party member (never the hunter's own pet).
    Unit* const victim = target->GetVictim();
    if (!victim || !victim->IsAlive() || victim == bot)
        return false;
    Player* const owner = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (!owner || owner == bot || !bot->IsInSameRaidWith(owner))
        return false;
    HunterKitState* const state = GetHunterKitState(ai);
    if (!state)
        return false;
    float maxRange = 0.0f, minRange = 0.0f;
    if (!ai->GetSpellRange("auto shot", &maxRange, &minRange) || minRange <= 0.0f)
        return false;
    uint32 const nowMs = WorldTimer::getMSTime();
    uint64 const targetRaw = GuidKeyCompat(target->GetGUID());
    HunterStepOutChoiceFacts facts;
    facts.inDeadZone = bot->GetDistance(target) < minRange;
    facts.victimOnBot = victim == bot;
    facts.episodeOpen = HunterStepOutEpisodeOpen(*state, targetRaw, nowMs);
    facts.moving = !bot->IsStopped() || sServerFacade.isMoving(bot);
    facts.attemptAgeMs = nowMs - state->stepOutAttemptMs;
    facts.attempts = state->stepOutAttempt;
    facts.retryBlocked = HunterStepOutRealRangeEnabled(bot) && HunterStepOutRetryWait(*state, nowMs);
    facts.stuckMeleeAllowed = true;
    facts.inMeleeReach = bot->IsWithinMeleeRange(target);
    facts.targetInFight = true;
    return DecideHunterStepOut(facts) == HunterStepOutChoice::Melee;
}

bool ai::HunterHasLoadedRangedWeapon(PlayerbotAI* playerbotAi)
{
    if (!playerbotAi)
        return false;

    Player* bot = playerbotAi->GetBot();
    if (!bot)
        return false;

    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (!ranged)
        return false;

    if (ranged->GetTemplate()->GetSubClass() == ITEM_SUBCLASS_WEAPON_THROWN)
        return true;

    return HunterHasRangedAmmo(playerbotAi);
}

// Core timing (Unit::_UpdateAutoRepeatSpell, SpellInfo::CalcCastTime): the
// ranged attack timer counts down the time to the next Auto Shot and keeps
// running while a cast pauses the repeat; on resume the core raises it to
// 500 ms if lower. The real cast is the base cast time scaled by ranged haste
// plus a flat 500 ms that CalcCastTime adds to every SPELL_ATTR_RANGED spell.
// Without a Spell object CalcCastTime adds the 500 but skips the haste, so the
// haste is applied here. Unit::Update runs spell events before
// _UpdateSpells, so the repeat resumes in the tick the cast ends; the margin
// is one world tick (50 ms) of slack, not a latency guess.
bool ai::HunterSteadyShotFitsAutoShotWindow(PlayerbotAI* playerbotAi, uint32 spellId)
{
    static constexpr uint32 kRangedCastExtraMs = 500;
    static constexpr uint32 kAutoShotWindupMs = 500;
    static constexpr uint32 kResumeMarginMs = 50;

    if (!playerbotAi || !spellId)
        return false;

    Player* bot = playerbotAi->GetBot();
    if (!bot)
        return false;

    // Cheapest check first: no ranged cast fits below this.
    uint32 const timer = bot->getAttackTimer(RANGED_ATTACK);
    if (timer <= kRangedCastExtraMs + kAutoShotWindupMs + kResumeMarginMs)
        return false;

    SpellInfo const* spellInfo = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!spellInfo)
        return false;

    uint32 castTime = spellInfo->CalcCastTime();
    if ((spellInfo->Attributes & SPELL_ATTR0_USES_RANGED_SLOT) && castTime >= kRangedCastExtraMs)
        castTime = uint32((castTime - kRangedCastExtraMs) * bot->m_modAttackSpeedPct[RANGED_ATTACK]) + kRangedCastExtraMs;

    return timer > castTime + kAutoShotWindupMs + kResumeMarginMs;
}

std::string ai::OrderedStingFor(PlayerbotAI* ai)
{
    std::string const word = ChoiceOrderedWord(CHOICE_STING,
        ai->GetAiObjectContext()->GetValue<std::string>("manual saved string", ChoiceOrderKey(CHOICE_STING))->Get());
    if (word.empty())
        return std::string();
    std::string const spell = ChoiceSpell(CHOICE_STING, word);
    return ai->HasSpell(spell) ? spell : std::string();
}

// A sting row the saved `.bot choice sting` order allows (all of them on auto).
static bool HunterStingAllowed(PlayerbotAI* ai, char const* spell)
{
    std::string const ordered = ai::OrderedStingFor(ai);
    return ordered.empty() || ordered == spell;
}

// Viper Sting leeches the target's mana to the hunter, so it is only worth the global when the hunter is
// the one short on mana (mod-playerbots: own mana < 50) and the target has mana to give. Serpent Sting is the
// default sting otherwise. An explicit viper order ('sting viper' or `.bot choice sting viper`) bypasses the
// own-mana gate; an explicit serpent order always allows Serpent Sting.
static bool HunterWantsViperSting(PlayerbotAI* ai, const std::string& targetName)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    if (!ai->HasSpell("viper sting") || AI_VALUE2(uint8, "mana", targetName) < 10)
        return false;

    return ai->HasStrategy("sting viper", BotState::BOT_STATE_COMBAT) || ai::OrderedStingFor(ai) == "viper sting" ||
           AI_VALUE2(uint8, "mana", "self target") < 50;
}

bool CastSerpentStingAction::isUseful()
{
    if (!HunterStingAllowed(ai, "serpent sting"))
        return false;
    return HunterHasRangedAmmo(ai) && CastRangedDebuffSpellAction::isUseful() && AI_VALUE2(uint8, "health", GetTargetName()) > 50 &&
           (ai->HasStrategy("sting serpent", BotState::BOT_STATE_COMBAT) || ai::OrderedStingFor(ai) == "serpent sting" ||
            !HunterWantsViperSting(ai, GetTargetName()));
}

bool CastViperStingAction::isUseful()
{
    return HunterStingAllowed(ai, "viper sting") && HunterHasRangedAmmo(ai) && CastRangedDebuffSpellAction::isUseful() &&
           HunterWantsViperSting(ai, GetTargetName());
}

bool CastScorpidStingAction::isUseful()
{
    return HunterStingAllowed(ai, "scorpid sting") && HunterHasRangedAmmo(ai) && CastSpellAction::isUseful();
}

bool CastSerpentStingOnAttackerAction::isUseful()
{
    return HunterStingAllowed(ai, "serpent sting") && CastRangedDebuffSpellOnAttackerAction::isUseful();
}

bool CastViperStingOnAttackerAction::isUseful()
{
    return HunterStingAllowed(ai, "viper sting") && CastRangedDebuffSpellOnAttackerAction::isUseful();
}

bool CastChoiceStingAction::isUseful()
{
    std::string const ordered = ai::OrderedStingFor(ai);
    if (ordered.empty())
        return false;
    SetSpellName(ordered);
    return HunterHasRangedAmmo(ai) && CastRangedDebuffSpellAction::isUseful();
}

bool CastChoiceStingAction::isPossible()
{
    std::string const ordered = ai::OrderedStingFor(ai);
    if (ordered.empty())
        return false;
    SetSpellName(ordered);
    return CastRangedDebuffSpellAction::isPossible();
}

bool CastChoiceStingAction::Execute(Event& event)
{
    std::string const ordered = ai::OrderedStingFor(ai);
    if (ordered.empty())
        return false;
    SetSpellName(ordered);
    return CastRangedDebuffSpellAction::Execute(event);
}

bool FeedPetAction::Execute(Event& event)
{
    Pet* pet = bot->GetPet();
    if (pet && pet->getPetType() == HUNTER_PET && pet->GetHappinessState() != Pet::HAPPY)
        pet->SetPower(POWER_HAPPINESS, pet->GetMaxPower(POWER_HAPPINESS));

    return true;
}

Unit* DefendPetAction::GetTarget()
{
    Unit* pet = AI_VALUE(Unit*, "pet target");
    if (!pet || !pet->IsAlive())
        return nullptr;
    Unit* victim = pet->GetVictim();
    if (!victim || victim->IsPlayer() || !victim->IsInWorld() || !victim->IsAlive())
        return nullptr;
    return victim;
}

bool CastAutoShotAction::isUseful()
{
    if (!ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT))
        return false;
    // No ranged weapon (the item cheat waives only the ammo): Auto Shot cannot start, so the melee switch owns the fight.
    if (!HunterHasLoadedRangedWeapon(ai))
        return false;
    return AI_VALUE(uint32, "active spell") != AI_VALUE2(uint32, "spell id", getName());
}

bool HunterEquipAmmoAction::Execute(Event& event)
{
    // Get ranged weapon
    Item* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    if (!ranged)
        return false;

    uint32 ammoClass = ITEM_CLASS_PROJECTILE;
    uint32 subClass = 0;

    switch (ranged->GetTemplate()->GetSubClass())
    {
    case ITEM_SUBCLASS_WEAPON_GUN:
        subClass = ITEM_SUBCLASS_BULLET;
        break;
    case ITEM_SUBCLASS_WEAPON_BOW:
    case ITEM_SUBCLASS_WEAPON_CROSSBOW:
        subClass = ITEM_SUBCLASS_ARROW;
        break;
    case ITEM_SUBCLASS_WEAPON_THROWN:
        ammoClass = ITEM_CLASS_WEAPON;
        subClass = ITEM_SUBCLASS_WEAPON_THROWN;
        break;
    }

    uint32 currentAmmoId = bot->GetAmmoId();
    ItemTemplate const* bestAmmoProto = nullptr;
    auto checkAmmo = [&](Item* item)
    {
        if (!item)
            return;
        ItemTemplate const* proto = item->GetTemplate();
        if (!proto)
            return;
        if (proto->GetClass() == ammoClass && proto->GetSubClass() == subClass)
            if (!bestAmmoProto || proto->GetBaseItemLevel() > bestAmmoProto->GetBaseItemLevel())
                bestAmmoProto = proto;
    };

    // The backpack (bag 0's item slots): InitAmmo stores fresh stacks here,
    // so ignoring it left the action blind.
    for (uint8 slot = INVENTORY_SLOT_ITEM_START; slot < TortoiseBots::BackpackSlotEnd(bot); ++slot)
        checkAmmo(bot->GetItemByPos(INVENTORY_SLOT_BAG_0, slot));

    // Equipped bags (slots 19..22)
    for (int i = INVENTORY_SLOT_BAG_START; i < INVENTORY_SLOT_BAG_END; ++i)
    {
        if (Bag* bag = (Bag*)bot->GetItemByPos(INVENTORY_SLOT_BAG_0, i))
        {
            for (uint32 j = 0; j < bag->GetBagSize(); ++j)
                checkAmmo(bag->GetItemByPos(j));
        }
    }

    // Equip best ammo if not already equipped. SetAmmo refreshes the ranged damage and refuses a stack the
    // bot does not hold or cannot use (false: nothing changed).
    if (bestAmmoProto && currentAmmoId != bestAmmoProto->GetId())
        return bot->SetAmmo(bestAmmoProto->GetId());

    return false;
}

bool CastAutoShotAction::Execute(Event& event)
{
    if (!bot->IsStopped())
    {
        ai->StopMoving();
    }

    bool const executed = CastSpellAction::Execute(event);

    // Hunter ranged telemetry: one row per (re)start of the ranged auto-attack
    // (the core keeps the shot repeating on its own); see HunterRangedTelemetry.h.
    LogHunterRangedEvent(ai, "AutoShot", std::string("cast=") + (executed ? "1" : "0"));

    return executed;
}

bool HunterStepOutAction::isPossible()
{
    if (MovementAction::isPossible())
        return true;
    if (HunterStepOutRealRangeEnabled(bot))
        LogHunterRangedEvent(ai, "StepOutBlocked", std::string("reason=") + HunterStepOutBlockedReason(ai, bot), 5);
    return false;
}

bool HunterStepOutAction::Execute(Event& event)
{
    Unit* target = AI_VALUE(Unit*, targetName);
    HunterKitState* state = GetHunterKitState(ai);
    if (!target || !state)
        return false;

    uint64 const targetRaw = GuidKeyCompat(target->GetGUID());
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const realRange = ai::HunterStepOutRealRangeEnabled(bot) && !ai::HunterPlayerStepStandsBack(ai, target);
    bool const playerLeash = !event.IsPlayerOrder() && ai::PlayerLeashPositioningApplies(ai, bot, target);
    bool const checkIdleRoute = realRange || playerLeash;

    // A step is already under way for this mob: let it finish. A finished
    // step that left the hunter inside is retried farther, up to
    // kHunterStepOutMaxAttempts per episode (HunterSwitchPolicy.h, #1018).
    bool const moving = !bot->IsStopped() || sServerFacade.isMoving(bot);
    if (HunterStepOutEpisodeOpen(*state, targetRaw, nowMs))
    {
        if (moving && nowMs - state->stepOutAttemptMs < kHunterStepOutWindowMs)
            return true;
        if (state->stepOutAttempt >= kHunterStepOutMaxAttempts)
            return false;
        // A failed attempt waits 1 s on the normal step-out; returning false lets the lower rows (melee
        // switch, flee, feign death, disengage) run. The kite row never waits: its trigger does not know it.
        if (realRange && waitsAfterFailedStep && HunterStepOutRetryWait(*state, nowMs))
            return false;
    }

    float maxRange = 0.0f;
    float minRange = 0.0f;
    if (!ai->GetSpellRange("auto shot", &maxRange, &minRange) || minRange <= 0.0f)
        return false;

    // Stamp the attempt before trying: a step that finds no spot counts as
    // an attempt, and the next one aims farther.
    BeginHunterStepOut(*state, targetRaw, nowMs);

    float const edge = bot->GetDistance(target);
    float const center = sServerFacade.GetDistance2d(bot, target);
    // Reach terms between centre and edge distance, constant for the step.
    float const reach = std::max(0.0f, center - edge);
    float const step = HunterStepOutLength(edge, minRange, state->stepOutAttempt);
    float const away = target->GetAbsoluteAngle(bot);
    WorldPosition const botPos(bot);
    HunterKitePoint const hunterPos{botPos.getX(), botPos.getY(), botPos.getZ()};
    bool const playerLedDungeon = ai->InPlayerLedDungeon();
    std::optional<HunterKitePoint> tankPos;
    Player* healer = nullptr;
    if (playerLedDungeon)
    {
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
        {
            if (member == bot || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
                continue;
            if (!tankPos && PlayerbotAI::IsTank(member))
            {
                tankPos = HunterKitePoint{member->GetPositionX(), member->GetPositionY(), member->GetPositionZ()};
                if (!playerLeash)
                    break;
            }
            if (playerLeash && PlayerbotAI::IsHeal(member, true) &&
                (!healer || botPos.sqDistance(WorldPosition(member)) < botPos.sqDistance(WorldPosition(healer))))
                healer = member;
        }
    }
    auto const closerTo = [&](WorldPosition const& spot, Player* member)
    {
        if (!member || !member->IsInWorld() || member->GetMap() != bot->GetMap())
            return false;
        WorldPosition const anchor(member);
        return spot.sqDistance(anchor) < botPos.sqDistance(anchor);
    };
    std::vector<ai::StandPullIdlePack> idlePacks;
    if (checkIdleRoute)
        ai::CollisionIdlePacksRead(ai, bot, idlePacks);
    ai::HunterStepOutRefusals refused;

    std::list<ObjectGuid> const& possibleTargets = AI_VALUE(std::list<ObjectGuid>, "possible targets");

    struct NearbyEnemy
    {
        Unit* unit;
        float currentDist;
        bool isUnpulled;
        bool victimOnBot;
    };

    std::vector<NearbyEnemy> nearbyEnemies;
    nearbyEnemies.reserve(possibleTargets.size());
    for (ObjectGuid const& guid : possibleTargets)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !sServerFacade.IsAlive(unit) || unit == bot)
            continue;
        if (unit->IsFriendlyTo(bot))
            continue;

        float const currentDist = sServerFacade.GetDistance2d(unit, botPos.getX(), botPos.getY());
        if (currentDist > sPlayerbotAIConfig.sightDistance)
            continue;

        bool const isUnpulled = !unit->GetVictim() && unit != target && (!checkIdleRoute || !unit->IsInCombat());
        bool const victimOnBot = unit->GetVictim() == bot;
        nearbyEnemies.push_back({ unit, currentDist, isUnpulled, victimOnBot });
    }

    auto const resolveFloor = [&](WorldPosition& cand)
    {
        float candZ = 0.0f;
        if (!cand.ResolveFloorHeight(botPos.getZ(), candZ))
        {
            ++refused.floor;
            return false;
        }
        cand.setZ(candZ);
        return true;
    };

    auto const seesTargetFrom = [&](WorldPosition const& cand)
    {
        return target->IsWithinLOS(cand.getX(), cand.getY(),
            cand.getZ() + bot->GetCollisionHeight(), LINEOFSIGHT_ALL_CHECKS);
    };

    auto const landingAllowed = [&](WorldPosition const& cand, float reachYd, float& minEnemyDist)
    {
        float const landingEdge = target->GetExactDist2d(cand.getX(), cand.getY()) - reachYd;
        if (landingEdge < minRange + 1.0f)
        {
            ++refused.tooNear;
            return false;
        }
        if (!bot->IsWithinLOS(cand.getX(), cand.getY(), cand.getZ() + bot->GetCollisionHeight()))
        {
            ++refused.sight;
            return false;
        }
        if (!ai::FightTetherAllowsPoint(ai, bot, cand.getX(), cand.getY(), cand.getZ()) ||
            !HunterKiteLandingAllowed(playerLedDungeon, tankPos, hunterPos, {cand.getX(), cand.getY(), cand.getZ()}))
        {
            ++refused.tether;
            return false;
        }

        minEnemyDist = landingEdge;
        for (NearbyEnemy const& enemy : nearbyEnemies)
        {
            float const d = sServerFacade.GetDistance2d(enemy.unit, cand.getX(), cand.getY());
            if (enemy.isUnpulled)
            {
                if (!checkIdleRoute)
                {
                    if (!IsShootingSpotSafeFromUnpulled(d, sPlayerbotAIConfig.aggroDistance))
                    {
                        ++refused.idlePack;
                        return false;
                    }
                }
            }
            else
            {
                if (!IsShootingSpotSafeFromEnemy(d, minRange, enemy.currentDist,
                        enemy.victimOnBot && enemy.unit != target))
                {
                    ++refused.tooNear;
                    return false;
                }

                if (d < minEnemyDist)
                    minEnemyDist = d;
            }
        }
        return true;
    };

    static float const offsets[] = { 0.0f, M_PI_F / 8, -M_PI_F / 8, M_PI_F / 4, -M_PI_F / 4,
        3 * M_PI_F / 8, -3 * M_PI_F / 8, M_PI_F / 2, -M_PI_F / 2 };
    std::array<WorldPosition, std::size(offsets)> positions;
    std::vector<ShootingSpotCandidate> candidates;
    candidates.reserve(std::size(offsets));

    for (float const offset : offsets)
    {
        float const heading = away + offset;
        WorldPosition cand = botPos + WorldPosition(0, step * cos(heading), step * sin(heading), 0.0f);
        float minEnemyDist = 0.0f;
        if (!resolveFloor(cand) || !landingAllowed(cand, reach, minEnemyDist))
            continue;
        if (!botPos.canPathTo(cand, bot))
        {
            ++refused.path;
            continue;
        }

        // Real waking range, 3D with the pack's floor, on the whole route from the hunter to the point.
        if (checkIdleRoute && ai::WalkWakesIdlePack(bot, botPos, cand, idlePacks))
        {
            ++refused.idlePack;
            continue;
        }

        positions[candidates.size()] = cand;
        bool const partySide = playerLeash && (closerTo(cand, ai->GetMaster()) || closerTo(cand, healer));
        candidates.push_back({heading, seesTargetFrom(cand), ScoreShootingSpot(minEnemyDist, offset), false, partySide});
    }

    bool moved = false;
    std::size_t const checks = realRange ? candidates.size() : std::min<std::size_t>(candidates.size(), 3);
    for (std::size_t i = 0; i < checks; ++i)
    {
        std::size_t const pick = ChooseShootingSpot(candidates);
        WorldPosition const& chosen = positions[pick];
        if (ai::OwnStepShutDoorPathVetoed(ai, bot, chosen.getX(), chosen.getY(), chosen.getZ(), "step out"))
        {
            ++refused.door;
            candidates[pick].refused = true;
            continue;
        }
        moved = MoveTo(bot->GetMapId(), chosen.getX(), chosen.getY(), chosen.getZ(), false, IsReaction(), false, false);
        if (!moved)
            ++refused.move;
        if (moved || !realRange)
            break;
        candidates[pick].refused = true;
    }

    bool ring = false;
    if (!moved && TryHunterStepOutRing(*state, realRange, WorldTimer::getMSTime()))
    {
        ring = true;
        float const ringReach = bot->GetCombatReach() + target->GetCombatReach();
        auto const points = HunterStepOutRingPoints(
            {target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()}, minRange + ringReach);
        std::array<std::vector<WorldPosition>, kHunterStepOutRingPointCount> routes;
        std::array<float, kHunterStepOutRingPointCount> lengths{};
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            WorldPosition cand(bot->GetMapId(), points[i].x, points[i].y, points[i].z);
            if (botPos.sqDistance2d(cand) > kHunterStepOutRingMaxYd * kHunterStepOutRingMaxYd)
            {
                ++refused.tooFar;
                continue;
            }
            float minEnemyDist = 0.0f;
            if (!resolveFloor(cand) || !landingAllowed(cand, ringReach, minEnemyDist))
                continue;
            if (!seesTargetFrom(cand))
            {
                ++refused.sight;
                continue;
            }
            auto route = botPos.GetPathTo(cand, bot);
            if (route.size() < 2 || !cand.isPathTo(route))
            {
                ++refused.path;
                continue;
            }
            float const length = botPos.GetPathLength(route);
            if (!HunterStepOutRingWalkWithinLimit(length))
            {
                ++refused.tooFar;
                continue;
            }
            lengths[i] = length;
            routes[i] = std::move(route);
        }

        std::list<ObjectGuid> const& ringEnemies = AI_VALUE(std::list<ObjectGuid>, "possible targets no los");
        auto const* clouds = CloudsForWalk();
        auto const routeAllowed = [&](std::vector<G3D::Vector3> const& vertices)
        {
            if (vertices.size() < 2)
            {
                ++refused.path;
                return false;
            }
            std::vector<WorldPosition> walked{botPos};
            std::vector<StandPullWalkPoint> way{{hunterPos.x, hunterPos.y, hunterPos.z}};
            for (std::size_t i = 1; i < vertices.size(); ++i)
            {
                auto const& point = vertices[i];
                walked.emplace_back(bot->GetMapId(), point.x, point.y, point.z);
                way.push_back({point.x, point.y, point.z});
            }
            float const length = botPos.GetPathLength(walked);
            if (!HunterStepOutRingWalkWithinLimit(length))
            {
                ++refused.tooFar;
                return false;
            }
            auto const& landing = walked.back();
            float minEnemyDist = 0.0f;
            if (!landingAllowed(landing, ringReach, minEnemyDist))
                return false;
            if (!seesTargetFrom(landing))
            {
                ++refused.sight;
                return false;
            }
            // The first check answers only in a bot-led run, the second only in a group a player leads.
            if (ai::OwnStepShutDoorVetoed(ai, bot, walked, "step out") ||
                ai::PlayerDungeonFollowRouteBlocked(ai, bot, vertices, landing))
            {
                ++refused.door;
                return false;
            }
            if (LedgeHoldStepOutRefused(ai, bot, vertices) ||
                StandLeashJudgeDestination(ai, bot, StandLeashSource::PointMove,
                    landing.getX(), landing.getY(), landing.getZ()).move != StandLeashMove::Allow)
            {
                ++refused.tether;
                return false;
            }
            if (CloudWalkVerdict(clouds, landing.getX(), landing.getY(), landing.getZ()) != CloudWalk::Allow)
            {
                ++refused.move;
                return false;
            }
            for (StandPullIdlePack const& pack : idlePacks)
            {
                if (!HunterStepOutPackAllowed(true, 0.0f, 0.0f, way, pack) &&
                    std::any_of(way.begin(), way.end(), [&](StandPullWalkPoint const& p)
                    {
                        return FormationPackSeen(bot, p.x, p.y, p.z, pack);
                    }))
                {
                    ++refused.idlePack;
                    return false;
                }
            }
            for (ObjectGuid const& guid : ringEnemies)
            {
                Unit* const enemy = ai->GetUnit(guid);
                if (enemy && enemy != target && enemy != bot && enemy->IsAlive() && !enemy->IsFriendlyTo(bot) &&
                    HunterStepOutRingCrossesMelee(way, {enemy->GetPositionX(), enemy->GetPositionY(),
                        enemy->GetPositionZ()}, bot->GetMeleeRange(enemy)))
                {
                    ++refused.melee;
                    return false;
                }
            }
            return true;
        };
        for (std::size_t const pick : HunterStepOutRingOrder(lengths))
        {
            auto const& route = routes[pick];
            WorldPosition const& end = route.back();
            if (!routeAllowed(botPos.toPointsArray(route)))
                continue;

            // The dispatch can change heights and smooth turns even on an exact route.
            bool guardRefused = false;
            launchGuard = [&](std::vector<G3D::Vector3> const& vertices)
            {
                guardRefused = !routeAllowed(vertices);
                return !guardRefused;
            };
            moved = MoveTo2(end, false, IsReaction(), false, false, nullptr, "hunter step out", &route);
            launchGuard = nullptr;
            if (moved)
            {
                StandLeashRouteExemptEnd(bot);
                break;
            }
            if (!guardRefused)
                ++refused.move;
        }
    }

    NoteHunterStepOutResult(*state, moved, WorldTimer::getMSTime());
    if (playerLeash && !moved && refused.idlePack)
        ai::TellPlayerLeashHeld(ai, bot);
    std::string details = std::string("moved=") + (moved ? "1" : "0") +
        " attempt=" + std::to_string(state->stepOutAttempt) +
        " idlePack=" + std::to_string(refused.idlePack) +
        " sight=" + std::to_string(refused.sight) +
        " path=" + std::to_string(refused.path) +
        " tether=" + std::to_string(refused.tether) +
        " floor=" + std::to_string(refused.floor) +
        " tooNear=" + std::to_string(refused.tooNear);
    if (realRange)
        details += std::string(ring ? " ring=1" : "") +
            " tooFar=" + std::to_string(refused.tooFar) +
            " melee=" + std::to_string(refused.melee) +
            " door=" + std::to_string(refused.door) +
            " move=" + std::to_string(refused.move);
    LogHunterRangedEvent(ai, "StepOut", details, ring ? 0 : 2);
    return moved;
}

bool CastFeignDeathAction::isUseful()
{
    if (!CastBuffSpellAction::isUseful() || !TortoiseBots::FeignDeathKeepsFight(bot))
        return false;
    bool mobOnHunter = false;
    for (Unit* attacker : bot->getAttackers())
        if (attacker && attacker->IsAlive() && attacker->GetVictim() == bot)
        {
            mobOnHunter = true;
            break;
        }
    // Raid groups: medium threat on a tank-held mob is not a feign (it
    // drops combat while the raid fights). Only a mob on the hunter or
    // near-max threat feigns; dungeons keep the old rule.
    Group* group = bot->GetGroup();
    uint8 threat = AI_VALUE2(uint8, "threat", "current target");
    return TortoiseBots::HunterFeignDeathRaidAllowed(group && group->isRaidGroup(), mobOnHunter, threat);
}

bool TrapOnTargetAction::Catches(Player* bot, Unit* enemy)
{
    bool const coming = enemy->GetVictim() == bot && !enemy->HasUnitState(UNIT_STATE_ROOT | UNIT_STATE_STUNNED);
    return HunterTrapCatches(bot->GetExactDist(enemy), enemy->GetCombatReach(), bot->GetDistance(enemy), coming);
}

bool TrapOnTargetAction::PartyHits(Unit* enemy)
{
    if (enemy->HasAuraType(SPELL_AURA_PERIODIC_DAMAGE))
        return true;
    for (Unit* attacker : enemy->getAttackers())
    {
        Player* const owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
        if (owner && bot->IsInSameRaidWith(owner))
            return true;
    }
    return false;
}

bool TrapOnTargetAction::HasCatch()
{
    Unit* const target = WalksToTrapTarget() ? AI_VALUE2(Unit*, GetTrapTargetName(), GetTrapSpellName())
                                             : AI_VALUE(Unit*, GetTrapTargetName());
    if (!target)
        return false;
    bool const inPlace = target == bot;
    bool const freezing = GetTrapSpellName() == "freezing trap";
    bool caught = !inPlace && Catches(bot, target) && !(freezing && PartyHits(target));
    if (!inPlace && !freezing)
        return caught;
    // In place any attacker counts; a freezing trap is not laid under a mob the party is hitting.
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
    {
        Unit* const enemy = ai->GetUnit(guid);
        if (!enemy || !enemy->IsAlive() || !Catches(bot, enemy))
            continue;
        if (freezing && PartyHits(enemy))
            return false;
        caught = caught || inPlace;
    }
    return caught;
}

bool TrapOnTargetAction::isUseful()
{
    if (!CastSpellAction::isUseful() || !ai->HasSpell(GetTrapSpellName()))
        return false;
    if (!WalksToTrapTarget())
        return HasCatch();
    Unit* const target = AI_VALUE2(Unit*, GetTrapTargetName(), GetTrapSpellName());
    if (!target || (GetTrapSpellName() == "freezing trap" && PartyHits(target)))
        return false;
    return HunterTrapWalkChoice(ai, bot, target, HasCatch()) != HunterTrapChoice::Hold;
}

bool TrapOnTargetAction::isPossible()
{
    return (!WalksToTrapTarget() || HasCatch()) && CastSpellAction::isPossible();
}

bool CastImmolationTrapOnTargetAction::Wanted(PlayerbotAI* ai, Player* bot, Unit* target) {
    if (!target || !sServerFacade.IsAlive(target)) return false;
    float const reach = target->GetCombatReach() + kHunterTrapReachYd;
    float const walk = std::max(0.0f, bot->GetExactDist(target) - reach) / std::max(1.0f, bot->GetSpeed(MOVE_RUN));
    float const life = ai->GetAiObjectContext()->GetValue<float>("estimated lifetime", "current target")->Get();
    return HunterImmolationTrapAllowed(life, walk, CcGuard(ai).BreakableCcNear(target, reach)); }
bool CastImmolationTrapOnTargetAction::isUseful() {
    return CastSpellAction::isUseful() && ai->HasSpell(GetSpellName()) && Wanted(ai, bot, AI_VALUE(Unit*, "current target")); }
bool CastImmolationTrapOnTargetAction::Execute(Event& event) { Unit* const target = AI_VALUE(Unit*, "current target");
    return target && !Catches(bot,target) ? MoveNear(target, sPlayerbotAIConfig.contactDistance, nullptr, false, "trap step")
        : CastSpellAction::Execute(event); }
bool HunterFreezeTrapStepAction::isUseful()
{
    Unit* const target = AI_VALUE2(Unit*, "cc target", "freezing trap");
    return target && bot->IsWithinMeleeRange(target) && !OpeningHoldFor(ai, bot, target, playerOrder) &&
        !HunterTrapGoesOff(bot->GetExactDist(target), target->GetCombatReach()) && MovementAction::isUseful() &&
        HunterTrapWalkChoice(ai, bot, target, TrapOnTargetAction::Catches(bot, target)) == HunterTrapChoice::Walk;
}

bool HunterFreezeTrapStepAction::Execute(Event& event)
{
    Unit* const target = AI_VALUE2(Unit*, "cc target", "freezing trap");
    return MoveNear(target, sPlayerbotAIConfig.contactDistance, nullptr, false, "trap step");
}

HunterTrapChoice ai::HunterTrapWalkChoice(PlayerbotAI* ai, Player* bot, Unit* target, bool catchesNow)
{
    bool const playerLed = ai->InPlayerLedDungeon();
    bool const ownPick = playerLed &&
        target != ai->GetAiObjectContext()->GetValue<Unit*>("rti cc target")->Get() && !StandPullPlayerOrdered(ai, target);
    float const edgeDistYd = bot->GetDistance(target);
    HunterTrapChoice choice = HunterTrapCcChoice(playerLed, ownPick, catchesNow, edgeDistYd, false);
    if (!ownPick || choice != HunterTrapChoice::Walk)
        return choice;
    // The path query last: only a walk that every cheap fact allows reads the sleeping groups and the way.
    std::vector<StandPullIdlePack> packs;
    CollisionIdlePacksRead(ai, bot, packs);
    bool const wakes = WalkWakesIdlePack(bot, WorldPosition(bot), WorldPosition(target), packs);
    choice = HunterTrapCcChoice(playerLed, ownPick, catchesNow, edgeDistYd, wakes);
    if (choice == HunterTrapChoice::Walk)
        if (HunterKitState* const state = GetHunterKitState(ai))
            state->trapWalkTarget = GuidKeyCompat(target->GetGUID());
    return choice;
}

// Called every engine tick (TbOrders.cpp). The walk onto the trap target is a chase, which follows a target that runs
// off and goes on when no trap row asks any more: it ends here once the walk rule no longer grants it.
void ai::HunterTrapWalkSupervise(PlayerbotAI* ai, Player* bot)
{
    if (bot->GetClass() != CLASS_HUNTER)
        return;
    HunterKitState* const state = GetHunterKitState(ai);
    if (!state || !state->trapWalkTarget)
        return;
    Unit* const target = bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE ?
        sServerFacade.GetChaseTarget(bot) : nullptr;
    // No chase of that unit any more, or it is the unit the bot fights now: the chase is not the trap's.
    if (!target || GuidKeyCompat(target->GetGUID()) != state->trapWalkTarget ||
        target == ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get())
    {
        state->trapWalkTarget = 0;
        return;
    }
    if (HunterTrapWalkChoice(ai, bot, target, TrapOnTargetAction::Catches(bot, target)) == HunterTrapChoice::Walk)
        return;
    state->trapWalkTarget = 0;
    ai->StopMoving();
    ai->ClearActionClock();
}

namespace ai
{
// The aspect the saved `.bot choice` order wants, as its spell name; empty
// on auto or when the bot no longer knows it (respec falls back to auto).
std::string OrderedAspectFor(PlayerbotAI* ai)
{
    std::string const stored =
        ai->GetAiObjectContext()->GetValue<std::string>("manual saved string", "choice aspect")->Get();
    if (stored.empty() || stored == "auto")
        return std::string();
    // Aspect of the wolf has no Forever spell, so no order can map to a name for it: ".bot choice aspect wolf"
    // stays accepted by the choice table and falls back to auto like any order the bot cannot cast.
    std::string const want = stored == "hawk" ? "aspect of the hawk" :
        stored == "monkey" ? "aspect of the monkey" :
        stored == "cheetah" ? "aspect of the cheetah" :
        stored == "pack" ? "aspect of the pack" :
        stored == "wild" ? "aspect of the wild" :
        stored == "beast" ? "aspect of the beast" :
        stored == "viper" ? "aspect of the viper" : "";
    if (want.empty() || !ai->HasSpell(want))
        return std::string();
    return want;
}
} // namespace ai

bool CastChoiceAspectAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (ordered.empty())
        return false;
    if (ai->HasAura(ordered, bot))
        return false;
    // Travel aspects never land in a fight, ordered or not (same rule as
    // their own upkeep rows).
    if ((ordered == "aspect of the cheetah" || ordered == "aspect of the pack") &&
        AI_VALUE(bool, "has attackers"))
        return false;
    SetSpellName(ordered);
    return ai->HasSpell(ordered) && CastBuffSpellAction::isUseful();
}

bool CastChoiceAspectAction::isPossible()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (ordered.empty())
        return false;
    SetSpellName(ordered);
    return CastBuffSpellAction::isPossible();
}

bool CastChoiceAspectAction::Execute(Event& event)
{
    std::string const ordered = OrderedAspectFor(ai);
    if (ordered.empty())
        return false;
    return ai->CastSpell(ordered, bot, nullptr, false);
}

bool CastAspectOfTheMonkeyAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the monkey";
    return CastBuffSpellAction::isUseful();
}

bool CastAspectOfTheHawkAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the hawk";
    return CastBuffSpellAction::isUseful();
}

bool CastAspectOfTheWildAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the wild";
    return CastBuffSpellAction::isUseful();
}

bool CastAspectOfTheBeastAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the beast";
    return CastBuffSpellAction::isUseful();
}

bool CastAspectOfTheCheetahAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the cheetah";
    return CastBuffSpellAction::isUseful() && !AI_VALUE(bool, "has attackers");
}

bool CastAspectOfThePackAction::isUseful()
{
    std::string const ordered = OrderedAspectFor(ai);
    if (!ordered.empty())
        return ordered == "aspect of the pack";
    return CastBuffSpellAction::isUseful() && !AI_VALUE(bool, "has attackers");
}

// A revive that leaves the pet dead has already cost the hunter all of its
// base mana (spell 982 is 100% power), so the non-combat row refires as soon
// as mana refills and the rest never finishes (runtime/PetRevivePolicy.h).
// Hold the retry; HuntersPetDeadTrigger clears it once the pet lives again.
bool CastRevivePetAction::isUseful()
{
    int32 const attemptSec = AI_VALUE2(int32, "manual int", kPetReviveAttemptValue);

    TortoiseBots::PetReviveBackoffInputs backoff;
    backoff.petDead = AI_VALUE(bool, "pet dead");
    // Only the stable-only case fails (the core's SummonPet loads the pet
    // asynchronously and the effect reads it back too early); a corpse that is
    // already out is revived by that same effect.
    backoff.petOut = bot->GetPet() != nullptr;
    backoff.attempted = attemptSec > 0;
    if (attemptSec > 0)
    {
        time_t const now = time(0);
        backoff.sinceAttemptSec = now > attemptSec ? uint32(now - attemptSec) : 0;
    }

    if (TortoiseBots::RevivePetBackedOff(backoff))
        return false;
    return CastBuffSpellAction::isUseful();
}

bool CastRevivePetAction::Execute(Event& event)
{
    bool const cast = CastBuffSpellAction::Execute(event);
    if (cast)
        SET_AI_VALUE2(int32, "manual int", kPetReviveAttemptValue, int32(time(0)));
    return cast;
}
