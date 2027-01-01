// The charmed-ally hold (AiPlayerbot.DungeonRunCharmYield): while a creature charms a group member the core turns that
// member hostile for the duration, so the bot's own area blast or bolt would kill it. This is the veto the always-on
// "avoid aoe" strategy carries (CharmedAllyHoldMultiplier); the pure reach rules are in playerbot/CharmYieldPolicy.h.

#include "playerbot/playerbot.h"
#include "playerbot/CharmYieldPolicy.h"
#include "playerbot/BossPlanTarget.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/SideRoomGlue.h"
#include "playerbot/policy/combat/AoeOffPolicy.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"
#include "playerbot/policy/combat/CcAreaGuardPolicy.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "playerbot/strategy/actions/AttackAction.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "playerbot/strategy/hunter/HunterActions.h"
#include "playerbot/strategy/triggers/DungeonTriggers.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/PeriodicDamageAura.h"
#include "playerbot/strategy/values/TargetValue.h"
#include "playerbot/strategy/values/PositionValue.h"
#include "playerbot/strategy/values/ThreatValues.h"
#include "host/TbGridHelpers.h"
#include "host/TbSpellHelpers.h"
#include "host/TbSpellTargetingPure.h"
#include "host/run/TbRunGuidePure.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunPlan.h"
#include "TbBotMgr.h"
#include "Pet.h"
#include "SpellMgr.h"

#include <algorithm>
#include <set>
#include <string_view>

using namespace ai;

namespace
{
// Whether the action damages enemies in an area: the threat mark, the shared action-name set (the thrown consumables,
// the class blasts the mark misses) or the spell's own shape (IsEnemyAreaSpell: every effect enumerating enemy units in
// an area, chains included).
bool IsAreaDamageAction(PlayerbotAI* ai, Action* action)
{
    if (!action)
        return false;
    // Heals and the melee sibling of the attacker debuff carry ACTION_THREAT_AOE (GenericSpellActions.h) but hit no
    // area: the same early returns FocusMultiplier makes before it reads the mark.
    if (dynamic_cast<CastHealingSpellAction*>(action) != nullptr)
        return false;
    if (dynamic_cast<CastMeleeDebuffSpellOnAttackerAction*>(action) != nullptr)
        return false;
    if (action->GetThreatType() == ActionThreatType::ACTION_THREAT_AOE)
        return true;
    if (IsAreaSpellAction(action->GetName()))
        return true;
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (!cast)
        return false;
    AiObjectContext* context = ai->GetAiObjectContext();
    uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());
    return IsEnemyAreaSpell(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE));
}

// A buff that turns the bot's own swings into an area: Sweeping Strikes and Blade Flurry copy each melee hit onto
// nearby enemies, so a held member in melee reach is damaged without the action looking like an area cast.
bool IsCleaveToggleAction(Action* action)
{
    if (!action)
        return false;
    std::string const& name = action->GetName();
    return name == "sweeping strikes" || name == "blade flurry";
}

// Whether a single-target action hurts the unit it names: an attack (a swing, an assist, a taunt, a wand shot) or a
// cast at a hostile pick (damage, interrupt, stun, silence, CC). Heals, buffs, cures and protection cast on a party
// member are not harm: their target names are "party member ..." or "self target", and healing the charmed member
// stays allowed.
bool IsHarmfulTargetedAction(Action* action)
{
    if (!action)
        return false;
    if (dynamic_cast<CastHealingSpellAction*>(action) != nullptr ||
        dynamic_cast<CastBuffSpellAction*>(action) != nullptr)
        return false;
    std::string const targetName = action->GetTargetName();
    if (targetName == "self target" || targetName.compare(0, 12, "party member") == 0)
        return false;
    return dynamic_cast<AttackAction*>(action) != nullptr ||
           dynamic_cast<CastSpellAction*>(action) != nullptr;
}

// Mechanics that make a cast control or interrupt the charmed member instead of plain damage; the damage-break rule
// allows single-target damage only.
// A snare on a damage spell does no harm here (Frostbolt carries MECHANIC_SNARE and is still direct damage); a
// snare with no direct damage is refused by the shape below.
constexpr std::uint64_t kNoDamageBreakMechanicMask =
    (1ull << MECHANIC_CHARM) | (1ull << MECHANIC_DISORIENTED) | (1ull << MECHANIC_FEAR) |
    (1ull << MECHANIC_ROOT) | (1ull << MECHANIC_SILENCE) | (1ull << MECHANIC_SLEEP) |
    (1ull << MECHANIC_STUN) | (1ull << MECHANIC_FREEZE) |
    (1ull << MECHANIC_KNOCKOUT) | (1ull << MECHANIC_POLYMORPH) | (1ull << MECHANIC_BANISH) |
    (1ull << MECHANIC_SHACKLE) | (1ull << MECHANIC_TURN) | (1ull << MECHANIC_HORROR) |
    (1ull << MECHANIC_INTERRUPT) | (1ull << MECHANIC_SAPPED);
// How far a standing Searing Totem picks its own targets.
constexpr float kSearingTotemRangeYd = 20.0f;
// How far from the shaman the core sets the totem (a totem summon with no radius of its own).
constexpr float kSearingTotemDropYd = 3.0f;
// The player-tank guide's control-spell check still counts a pure snare (no damage), as before the damage-break mask
// dropped MECHANIC_SNARE for Frostbolt.
constexpr std::uint64_t kGuideControlMechanicMask = kNoDamageBreakMechanicMask | (1ull << MECHANIC_SNARE);

CharmedAllySpellShape SpellDamageShape(SpellInfo const* info, std::string const& spellName)
{
    CharmedAllySpellShape shape;
    if (!info)
        return shape;
    shape.positive = info->IsPositive();
    shape.area = IsEnemyAreaSpell(info);
    shape.channeled = info->IsChanneled();
    shape.controlOrInterruptMechanic = (info->GetAllEffectsMechanicMask() & kNoDamageBreakMechanicMask) != 0;
    shape.finisher = CharmedAllyFinisherSpell(spellName);
    auto const& effects = info->GetEffects();
    size_t const effectCount = std::min<size_t>(MAX_EFFECT_INDEX, effects.size());
    for (size_t i = 0; i < effectCount; ++i)
    {
        SpellEffectInfo const& effect = effects[i];
        if (effect.Effect == SPELL_EFFECT_INTERRUPT_CAST)
            shape.interruptCast = true;
        if (IsPeriodicDamageAura(effect.ApplyAuraName))
            shape.periodicDamage = true;
        if (effect.Effect == SPELL_EFFECT_SCHOOL_DAMAGE ||
            effect.Effect == SPELL_EFFECT_WEAPON_DAMAGE ||
            effect.Effect == SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL ||
            effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE ||
            effect.Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG ||
            effect.Effect == SPELL_EFFECT_HEALTH_LEECH)
            shape.directDamage = true;
    }
    return shape;
}

bool PlayerLedCharmBlocksTargetSpell(SpellInfo const* info)
{
    if (!TortoiseBots::spelltarget::TargetsEnemy(info->Id, info->IsPositive()))
        return false;
    if (IsEnemyAreaSpell(info) || info->IsChanneled())
        return true;
    bool control = false;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (!effect.IsEffect())
            continue;
        if (effect.Effect != SPELL_EFFECT_APPLY_AURA)
            return true;
        if (effect.ApplyAuraName == SPELL_AURA_TRANSFORM)
            continue;
        if (effect.ApplyAuraName != SPELL_AURA_MOD_CONFUSE && effect.ApplyAuraName != SPELL_AURA_MOD_FEAR &&
            effect.ApplyAuraName != SPELL_AURA_MOD_STUN)
            return true;
        control = true;
    }
    return !control;
}

// Whether an action is direct single-target damage (a swing, a wand shot, a direct-damage spell): the only action
// a damage-break charmed member takes. Damage-over-time auras, channels, execute-type finishers, area damage, crowd
// control, interrupts, taunts, buffs and heals are excluded here, and the caller has already checked the member is
// in reach of no area action.
bool IsSingleTargetDamageAction(PlayerbotAI* ai, Action* action)
{
    if (!action)
        return false;
    if (dynamic_cast<CastCrowdControlSpellAction*>(action) != nullptr ||
        dynamic_cast<CastInterruptSpellAction*>(action) != nullptr ||
        dynamic_cast<CastSnareSpellAction*>(action) != nullptr ||
        dynamic_cast<CastProtectSpellAction*>(action) != nullptr ||
        dynamic_cast<CastBuffSpellAction*>(action) != nullptr ||
        dynamic_cast<CastHealingSpellAction*>(action) != nullptr)
        return false;
    if (dynamic_cast<AttackAction*>(action) != nullptr || dynamic_cast<CastShootAction*>(action) != nullptr)
        return true;
    CastSpellAction* cast = dynamic_cast<CastSpellAction*>(action);
    if (!cast)
        return false;
    std::string const targetName = action->GetTargetName();
    if (targetName == "self target" || targetName.compare(0, 12, "party member") == 0)
        return false;
    std::uint32_t spellId = cast->GetSpellID();
    if (!spellId)
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        spellId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());
    }
    return CharmedAllyDirectDamageSpellShape(
        SpellDamageShape(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE), cast->GetSpellName()));
}

// Whether an action is only an auto-attack: a melee swing (the melee and attack actions), a wand's Shoot or a hunter's
// Auto Shot. These are the only actions the sole attacker takes below the sole-attacker line.
bool IsAutoAttackAction(Action* action)
{
    if (!action)
        return false;
    if (dynamic_cast<AttackAction*>(action) != nullptr || dynamic_cast<CastShootAction*>(action) != nullptr)
        return true;
    CastSpellAction* const cast = dynamic_cast<CastSpellAction*>(action);
    return cast && cast->GetSpellName() == "auto shot";
}

// The creature-charmed members of the bot's group, read once per AI update: the hold multiplier asks for every action
// the engine weighs, and the roster cannot change inside one update. The charmer GUID stays the cheap filter; only
// charmed members pay the small damage-break aura table lookup.
constexpr std::size_t kCharmedAllyMax = 40; // a raid's member slots
struct CharmedAllyCache
{
    PlayerbotAI* ai = nullptr;
    Player* bot = nullptr;
    uint32 tick = 0;
    bool valid = false;
    bool playerLed = false;
    std::size_t count = 0;
    Player* members[kCharmedAllyMax] = {};
    ObjectGuid protectedUnits[kCharmedAllyMax * 2];
    std::uint32_t breakBelowPct[kCharmedAllyMax] = {};
    std::uint32_t expectedAttackers[kCharmedAllyMax] = {};
    std::uint32_t pendingDamagePct[kCharmedAllyMax] = {};
    bool soleAttacker[kCharmedAllyMax] = {};
};
thread_local CharmedAllyCache t_charmedAllies;

const CharmedAllyCache& CharmedAllies(PlayerbotAI* ai, Player* bot)
{
    uint32 const tick = ai->UpdateTick();
    if (t_charmedAllies.valid && t_charmedAllies.ai == ai && t_charmedAllies.bot == bot &&
        t_charmedAllies.tick == tick)
        return t_charmedAllies;
    t_charmedAllies = CharmedAllyCache();
    t_charmedAllies.ai = ai;
    t_charmedAllies.bot = bot;
    t_charmedAllies.tick = tick;
    t_charmedAllies.valid = true;
    Group* group = bot ? bot->GetGroup() : nullptr;
    if (!group)
        return t_charmedAllies;
    t_charmedAllies.playerLed = ai->PlayerLedCharmProtection();
    if (t_charmedAllies.playerLed)
    {
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member)
                continue;
            for (Unit* unit : {static_cast<Unit*>(member), static_cast<Unit*>(member->GetPet())})
                if (t_charmedAllies.count < kCharmedAllyMax * 2 && unit && unit->IsAlive() &&
                    AttackersValue::PlayerLedCharmedAlly(unit, bot))
                    t_charmedAllies.protectedUnits[t_charmedAllies.count++] = unit->GetGUID();
        }
        return t_charmedAllies;
    }
    for (Player* member : LiveGroupMembers(group))
    {
        if (t_charmedAllies.count >= kCharmedAllyMax)
            break;
        if (!member || member == bot)
            continue;
        ObjectGuid const charmer = member->GetCharmerGUID();
        // A player charmer is the core's business (it installs its own AI); only a creature's charm leaves the bot's
        // own AI running beside the charmer's control.
        if (charmer.IsEmpty() || charmer.IsPlayer())
            continue;
        std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
            [member](std::uint32_t spellId) { return member->HasAura(spellId); });
        std::uint32_t const healthPct = breakBelowPct != 0 && member->GetMaxHealth()
            ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(member->GetHealth()) * 100u /
                member->GetMaxHealth())
            : 100u;
        std::uint32_t const expected = breakBelowPct != 0
            ? AttackersValue::CharmedAllyExpectedAttackerCount(member, bot)
            : 1u;
        std::uint32_t const pending = breakBelowPct != 0
            ? AttackersValue::CharmedAllyPendingDamagePct(member, bot)
            : 0u;
        bool const needSole = breakBelowPct != 0 &&
            AttackersValue::CharmBreakAttackerRole(bot, member) &&
            healthPct < ai::CharmedAllySoleAttackerBelowPct(breakBelowPct, expected, pending);
        t_charmedAllies.members[t_charmedAllies.count] = member;
        t_charmedAllies.breakBelowPct[t_charmedAllies.count] = breakBelowPct;
        t_charmedAllies.expectedAttackers[t_charmedAllies.count] = expected;
        t_charmedAllies.pendingDamagePct[t_charmedAllies.count] = pending;
        t_charmedAllies.soleAttacker[t_charmedAllies.count] = needSole &&
            AttackersValue::CharmedAllyDamageBreakSoleAttacker(member, bot) == bot;
        ++t_charmedAllies.count;
    }
    return t_charmedAllies;
}

bool BlocksAreaSpell(PlayerbotAI* ai, Player* bot, SpellInfo const* info, Unit* target, bool explicitDst,
    float dstX, float dstY, float dstZ);

// A totem or trap laid where the bot stands, with a charmed member inside its blast (bot-led groups; `charmed.members`
// is empty in a player-led one).
bool StandingAreaReachesCharmed(Player* bot, CharmedAllyCache const& charmed, bool keyOn, uint32 spellId)
{
    for (std::size_t i = 0; i < charmed.count; ++i)
    {
        Player* const member = charmed.members[i];
        if (member && member->GetMapId() == bot->GetMapId() &&
            CharmedAllyStandingAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, spellId, bot->GetDistance(member)))
            return true;
    }
    return false;
}

// Whether this action stands down because a creature-charmed group member would take it: a hostile ally is healable
// damage for the duration, while an ally's blast or bolt on it is not. A single-target attack, damage, interrupt or CC
// cast aimed at the member is refused by identity. An area action (class area damage, thrown explosives, a tank area
// such as Thunder Clap, the Sweeping Strikes and Blade Flurry toggles) is judged by reach: a self-centred blast has no
// point but the bot; anything else is judged at its target, and an action with nothing picked yet from the bot, the
// conservative side.
bool CharmedAllyVeto(PlayerbotAI* ai, Player* bot, Action* action)
{
    if (!action || !ai || !bot)
        return false;
    const CharmedAllyCache& charmed = CharmedAllies(ai, bot);
    if (charmed.count == 0)
        return false;
    bool const cleave = IsCleaveToggleAction(action);
    bool const area = !cleave && IsAreaDamageAction(ai, action);
    if (charmed.playerLed)
    {
        Unit* const target = action->GetTarget();
        if (CastSpellAction* const cast = dynamic_cast<CastSpellAction*>(action))
        {
            AiObjectContext* context = ai->GetAiObjectContext();
            uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());
            if (SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE))
            {
                if (AttackersValue::PlayerLedCharmedAlly(target, bot) && PlayerLedCharmBlocksTargetSpell(info))
                    return true;
                if (!cleave)
                    return BlocksAreaSpell(ai, bot, info, target, false, 0.0f, 0.0f, 0.0f);
            }
        }
        if (!cleave && !area)
            return IsHarmfulTargetedAction(action) && AttackersValue::PlayerLedCharmedAlly(target, bot);
        for (std::size_t i = 0; i < charmed.count; ++i)
        {
            Unit* const unit = ai->GetUnit(charmed.protectedUnits[i]);
            if (AttackersValue::PlayerLedCharmedAlly(unit, bot) &&
                (cleave || !target ? bot : target)->GetDistance(unit) <= kCharmedAllyAreaYd)
                return true;
        }
        return false;
    }
    bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield;
    // Magma Totem and Explosive Trap aim at the bot itself, so no test below refuses them; refused here, the bot takes its
    // next row instead of trying a refused cast again and again.
    if (CastSpellAction* const cast = dynamic_cast<CastSpellAction*>(action))
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        uint32 const spellId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());
        if (StandingAreaReachesCharmed(bot, charmed, keyOn, spellId))
            return true;
    }
    if (!cleave && !area)
    {
        Unit* const aimed = action->GetTarget();
        if (!aimed)
            return false;
        for (std::size_t i = 0; i < charmed.count; ++i)
        {
            if (charmed.members[i] != aimed)
                continue;
            std::uint32_t const breakBelowPct = charmed.breakBelowPct[i];
            bool const healingBuffOrProtect =
                dynamic_cast<CastHealingSpellAction*>(action) != nullptr ||
                dynamic_cast<CastBuffSpellAction*>(action) != nullptr ||
                dynamic_cast<CastProtectSpellAction*>(action) != nullptr;
            bool const harmful = IsHarmfulTargetedAction(action);
            bool damageBreakAttackAllowed = false;
            bool singleTargetDamage = false;
            if (breakBelowPct != 0 && harmful && !healingBuffOrProtect)
            {
                Player* const member = charmed.members[i];
                std::uint32_t const healthPct = member->GetMaxHealth()
                    ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(member->GetHealth()) * 100u /
                        member->GetMaxHealth())
                    : 100u;
                bool const damageDealer = AttackersValue::CharmBreakAttackerRole(bot, member);
                damageBreakAttackAllowed = CharmedAllyMayAttackWithBreak(true, true, false, damageDealer,
                    charmed.soleAttacker[i], breakBelowPct, healthPct,
                    charmed.expectedAttackers[i], charmed.pendingDamagePct[i]);
                // Below the sole-attacker line the one attacker only auto-attacks: no spell, no ability.
                singleTargetDamage = CharmedAllyDamageActionShapeAllowed(IsAutoAttackAction(action),
                    IsSingleTargetDamageAction(ai, action),
                    healthPct < CharmedAllySoleAttackerBelowPct(breakBelowPct, charmed.expectedAttackers[i],
                        charmed.pendingDamagePct[i]));
            }
            return CharmedAllyAimedActionVeto(keyOn, breakBelowPct != 0, healingBuffOrProtect, harmful,
                singleTargetDamage, damageBreakAttackAllowed);
        }
        return false;
    }
    Unit* const point = cleave ? nullptr : action->GetTarget();
    bool const selfCentred = !point || point == bot || action->GetTargetName() == "self target";
    // Blizzard, Volley, Rain of Fire and Hurricane land on the densest cluster, not at the target: judged from the point the
    // cast uses, on their own radius (CharmYieldPolicy.h CharmedAllyScriptedAreaVeto).
    uint32 scriptedId = 0;
    float sx = 0.0f, sy = 0.0f, sz = 0.0f;
    if (CastSpellAction* const cast = cleave ? nullptr : dynamic_cast<CastSpellAction*>(action))
    {
        AiObjectContext* context = ai->GetAiObjectContext();
        uint32 const castId = AI_VALUE2(uint32, "spell id", cast->GetSpellName());
        SpellInfo const* const castInfo = sSpellMgr->GetSpellInfo(castId, DIFFICULTY_NONE);
        if (castInfo && CharmedAllyScriptedAreaYd(castInfo->Id) > 0.0f &&
            ai::AreaSpellGroundPoint(ai, castInfo, point, sx, sy, sz))
            scriptedId = castInfo->Id;
    }
    for (std::size_t i = 0; i < charmed.count; ++i)
    {
        Player* const member = charmed.members[i];
        if (scriptedId)
        {
            if (CharmedAllyScriptedAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, scriptedId, member->GetDistance(sx, sy, sz)))
                return true;
            continue;
        }
        float const toPoint = selfCentred ? 0.0f : point->GetDistance(member);
        if (CharmedAllyAreaActionVeto(keyOn, charmed.breakBelowPct[i] != 0, cleave, toPoint,
                bot->GetDistance(member), selfCentred))
            return true;
    }
    return false;
}

// ---- the player-tank guide's hold (TortoiseBots.Run.PlayerTankGuide; TbRunGuidePure.h MayHarm) ----
// The same "this bot may not harm that unit" paths as the charmed member: the multiplier every bot carries and the cast gates.
// No guide, or the player dead or away: nothing is held.
namespace gd = TortoiseBots::run::guide;

// The enemies an area around `point` reaches: every attackable creature there, fighting or not (those are the ones it would pull).
// The player's selected unit.
Unit* GuideSelected(PlayerbotAI* ai, Player* player)
{
    return ai->GetUnit(player->GetTarget());
}

// A crowd-control mark or the control itself is on the unit: the two halves the run's own DoT rule reads (CcGuard).
bool GuideControlled(PlayerbotAI* ai, Unit* unit)
{
    CcGuard guard(ai);
    return guard.IsCcMarkedUnit(unit) || guard.IsCrowdControlledUnit(unit);
}

// Who fights the party, without what a crowd control holds.
std::vector<Unit*> GuideAttackers(PlayerbotAI* ai, Player* bot)
{
    std::vector<Unit*> out;
    AiObjectContext* context = ai->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "attackers"))
        if (Unit* const unit = ai->GetUnit(guid); unit && unit->IsAlive() && bot->IsValidAttackTarget(unit) &&
                !PossibleAttackTargetsValue::HasBreakableCC(unit, bot) && !GuideControlled(ai, unit))
            out.push_back(unit);
    return out;
}

// The player's own order: the bot's ordered attack target; and for a control spell the unit this bot's crowd-control mark is on.
bool GuideOrdered(PlayerbotAI* ai, Player* bot, Unit* unit, bool control)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    return (AI_VALUE(ObjectGuid, "explicit attack target") == unit->GetGUID() && ai::TargetOrderedByPlayer(ai, bot)) ||
        (control && AI_VALUE(Unit*, "rti cc target") == unit);
}

// A spell that only controls: a control mechanic and no damage of its own.
bool GuideControlSpell(SpellInfo const* info)
{
    CharmedAllySpellShape const shape = SpellDamageShape(info, TbSpellHelpers::SpellName(info) ? TbSpellHelpers::SpellName(info) : "");
    bool const controlMechanic = info && (info->GetAllEffectsMechanicMask() & kGuideControlMechanicMask) != 0;
    return controlMechanic && !shape.directDamage && !shape.periodicDamage && !shape.interruptCast;
}

std::vector<Unit*> GuideEnemiesAround(PlayerbotAI* ai, Player* bot, float x, float y, float z, float radius)
{
    std::vector<Unit*> out;
    AiObjectContext* context = ai->GetAiObjectContext();
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets no los"))
        if (Unit* const unit = ai->GetUnit(guid); unit && unit->IsAlive() && bot->IsValidAttackTarget(unit) &&
                unit->GetCreatureType() != CREATURE_TYPE_CRITTER && unit->GetDistance(x, y, z) <= radius)
            out.push_back(unit);    // a critter is no enemy: it would hold every area spell for ever
    return out;
}

gd::Enemy GuideEnemyOf(Player* bot, Player* player, Unit* unit)
{
    gd::Enemy e;
    e.hit = TortoiseBots::run::GuideHitSince(player, unit, e.sinceHitMs);
    e.onPlayer = unit->GetVictim() == player;
    e.playerThreat = ThreatValue::GetThreat(player, unit);
    e.botThreat = ThreatValue::GetThreat(bot, unit);
    e.onWeakMs = TortoiseBots::run::GuideOnWeakMs(bot, unit);
    return e;
}

gd::RaidVictim GuideRaidVictim(Player* bot, Player* player, Unit* unit)
{
    Unit* const target = unit->GetVictim();
    if (target == player)
        return gd::RaidVictim::Player;
    if (target == bot)
        return gd::RaidVictim::Self;
    Player* const victim = target ? target->ToPlayer() : nullptr;
    if (!victim || !victim->IsAlive() || victim->GetGroup() != player->GetGroup())
        return gd::RaidVictim::None;
    // Only for a bot tank: a damage dealer still helps a player tank with little health first (GuidePickTarget).
    bool const playerTank = PlayerbotAI::IsTank(bot) && !TortoiseBots::BotMgr::Instance().IsBot(victim->GetGUID()) &&
        PlayerbotAI::IsTank(victim);
    return gd::RaidMemberVictim(playerTank, PlayerbotAI::IsHeal(victim), victim->GetHealthPct());
}

// Whether `bot` may not harm `unit`; `area`: by an area spell or a cleave.
bool GuideHoldsUnit(PlayerbotAI* ai, Player* bot, Player* player, Unit* unit, bool area, bool raid, bool control = false)
{
    if (!unit || unit->IsPlayer() || !unit->IsAlive() || !bot->IsValidAttackTarget(unit))
        return false;
    if (!area && GuideOrdered(ai, bot, unit, control))
        return false;       // an order of the player always goes through
    if (GuideControlled(ai, unit))
        return true;        // a control mark lets only the control through
    if (raid && PlayerbotAI::IsTank(bot))
        return !gd::MayHarm({}, area, false, false, GuideRaidVictim(bot, player, unit), true);
    if (!raid && ai::SideRoomPlayerGuardian(ai, bot, unit))
        return false;
    gd::Enemy const enemy = GuideEnemyOf(bot, player, unit);
    bool const needsRescuer = raid || (!ai->IsRanged(bot) && !PlayerbotAI::IsHeal(bot));
    bool const nearest = !area && enemy.onWeakMs > gd::kWeakMs && needsRescuer && !gd::Free(enemy) &&
        !PlayerbotAI::IsHeal(bot) && TortoiseBots::run::GuideNearestMelee(bot, unit);
    return !gd::MayHarm(enemy, area, needsRescuer, nearest);
}

bool GuideHoldsArea(PlayerbotAI* ai, Player* bot, Player* player, float x, float y, float z, float radius, bool raid)
{
    for (Unit* const unit : GuideEnemiesAround(ai, bot, x, y, z, radius))
        if (GuideHoldsUnit(ai, bot, player, unit, true, raid))
            return true;
    return false;
}

// The action choice: an area action is held while any enemy it reaches is not the player's, another harmful one (a reach
// towards an enemy too) by the unit it names. Healing, buffs, cures and protection are never held.
bool GuideHoldVeto(PlayerbotAI* ai, Player* bot, Action* action)
{
    bool raid = false;
    Player* const player = action && ai && bot ? TortoiseBots::run::GuidePlayerOf(bot, &raid) : nullptr;
    if (!player || dynamic_cast<CastHealingSpellAction*>(action) || dynamic_cast<CastBuffSpellAction*>(action) ||
        dynamic_cast<CastProtectSpellAction*>(action) || dynamic_cast<CurePartyMemberAction*>(action))
        return false;
    bool const cleave = IsCleaveToggleAction(action);
    if (cleave || IsAreaDamageAction(ai, action))
    {
        Unit* const point = cleave ? nullptr : action->GetTarget();
        Unit* const at = !point || action->GetTargetName() == "self target" ? static_cast<Unit*>(bot) : point;
        return GuideHoldsArea(ai, bot, player, at->GetPositionX(), at->GetPositionY(), at->GetPositionZ(),
            kCharmedAllyAreaYd, raid);
    }
    Unit* const aimed = action->GetTarget();
    bool const control = dynamic_cast<CastCrowdControlSpellAction*>(action) ||
        (dynamic_cast<ReachTargetAction*>(action) && action->GetName() == "reach cc");
    return aimed && (IsHarmfulTargetedAction(action) || dynamic_cast<ReachTargetAction*>(action)) &&
        GuideHoldsUnit(ai, bot, player, aimed, false, raid, control);
}

// The target choice under the guide: an enemy the bot may not harm is nobody's pick. First one that stays on the healer or a
// weak member, then the player's own target, then any enemy he has hit (the lowest in health); else none.
Unit* GuidePickTarget(PlayerbotAI* ai, Player* bot, Player* player, bool raid)
{
    Unit* const selected = GuideSelected(ai, player);
    Unit* weak = nullptr;
    Unit* own = nullptr;
    Unit* his = nullptr;
    Unit* other = nullptr;
    for (Unit* const unit : GuideAttackers(ai, bot))
    {
        if (GuideHoldsUnit(ai, bot, player, unit, false, raid))
            continue;
        bool const onWeak = raid ? GuideRaidVictim(bot, player, unit) == gd::RaidVictim::Weak :
            TortoiseBots::run::GuideOnWeakMs(bot, unit) > gd::kWeakMs;
        if (onWeak)
            weak = !weak || unit->GetHealth() < weak->GetHealth() ? unit : weak;
        else if (raid && unit->GetVictim() == bot)
            own = !own || unit->GetHealth() < own->GetHealth() ? unit : own;
        else if (unit == selected)
            his = unit;
        else
            other = !other || unit->GetHealth() < other->GetHealth() ? unit : other;
    }
    return weak ? weak : own ? own : his ? his : other;
}

bool SpellIsCleaveToggle(uint32 spellId, char const* spellName)
{
    if (spellId == 12292u || spellId == 13877u)
        return true;
    if (!spellName)
        return false;
    auto eqFold = [](char const* a, char const* b)
    {
        for (; *a && *b; ++a, ++b)
        {
            unsigned char const ca = static_cast<unsigned char>(*a);
            unsigned char const la = (ca >= 'A' && ca <= 'Z') ? static_cast<unsigned char>(ca + ('a' - 'A')) : ca;
            if (la != static_cast<unsigned char>(*b))
                return false;
        }
        return *a == '\0' && *b == '\0';
    };
    return eqFold(spellName, "sweeping strikes") || eqFold(spellName, "blade flurry");
}

bool GuideRaidTauntHeld(Player* bot, Player* player, SpellInfo const* info, Unit* target, float const* dst)
{
    if (!info->HasEffect(SPELL_EFFECT_ATTACK_ME) && !info->HasAura(SPELL_AURA_MOD_TAUNT))
        return false;
    if (target && (target == player || target->GetVictim() == player))
        return true;
    bool atTarget = false;
    float radius = 0.0f;
    if (!EnemyAreaOf(info, atTarget, radius) && !IsEnemyAreaSpell(info) && target && target != bot)
        return false;
    Unit* const centre = atTarget && target ? target : bot;
    float const x = dst ? dst[0] : centre->GetPositionX();
    float const y = dst ? dst[1] : centre->GetPositionY();
    float const z = dst ? dst[2] : centre->GetPositionZ();
    float const reach = std::max(radius, kCharmedAllyAreaYd) + kCcAreaGuardMarginYd;
    for (Unit const* attacker : player->getAttackers())
        if (attacker->IsAlive() && attacker->GetVictim() == player && attacker->GetDistance(x, y, z) <= reach)
            return true;
    return false;
}

// The cast gate, under every way a spell goes out: an enemy area spell by every enemy it reaches (`dst`: the point of an
// explicit ground cast), another enemy spell by its target.
bool GuideHoldsSpell(PlayerbotAI* ai, uint32 spellId, Unit* target, float const* dst)
{
    Player* const bot = ai && spellId ? ai->GetBot() : nullptr;
    bool raid = false;
    Player* const player = bot ? TortoiseBots::run::GuidePlayerOf(bot, &raid) : nullptr;
    SpellInfo const* const info = player ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr;
    if (!info)
        return false;
    if (raid && GuideRaidTauntHeld(bot, player, info, target, dst))
        return true;
    bool const cleave = SpellIsCleaveToggle(info->Id, TbSpellHelpers::SpellName(info));
    if (!cleave && !TortoiseBots::spelltarget::TargetsEnemy(info->Id, info->IsPositive()))
        return false;
    bool atTarget = false;
    float radius = 0.0f;
    float const scripted = CharmedAllyScriptedAreaYd(info->Id);
    if (!cleave && !EnemyAreaOf(info, atTarget, radius) && !IsEnemyAreaSpell(info) && scripted <= 0.0f)
        return GuideHoldsUnit(ai, bot, player, target, false, raid, GuideControlSpell(info));
    float x = bot->GetPositionX(), y = bot->GetPositionY(), z = bot->GetPositionZ();
    if (dst)
        x = dst[0], y = dst[1], z = dst[2];
    else if (!cleave && (info->Targets & TARGET_FLAG_DEST_LOCATION))
        ai::AreaSpellGroundPoint(ai, info, target, x, y, z);
    else if (atTarget && target)
        x = target->GetPositionX(), y = target->GetPositionY(), z = target->GetPositionZ();
    float const reach = std::max({ radius, kCharmedAllyAreaYd, scripted > 0.0f ? scripted + kCcAreaGuardMarginYd : 0.0f });
    return GuideHoldsArea(ai, bot, player, x, y, z, reach, raid);
}

// A held bystander within a new Searing Totem's reach. Read from the grid, as the bot's target list is cut by its own attack
// range: one visit of the cells around the bot, and only when this totem's cast is asked.
bool HeldBystanderInTotemReach(Player* bot)
{
    if (!bot->IsInWorld())
        return false;
    std::list<Unit*> units;
    TortoiseBots::units::VisitUnfriendlyUnits(bot, kSearingTotemRangeYd + kSearingTotemDropYd, units);
    return std::any_of(units.begin(), units.end(),
        [bot](Unit* unit) { return TortoiseBots::run::AvoidHeldTarget(bot, unit); });
}

bool HeldBystanderBlocksSpell(PlayerbotAI* ai, Player* bot, SpellInfo const* info, Unit* target, float const* dest)
{
    if (TortoiseBots::run::BotLedRunLeadOfParty(bot).IsEmpty() &&
        !TortoiseBots::BotMgr::Instance().MasterAway(bot->GetGUID()))
        return false;
    if (TortoiseBots::spelltarget::TargetsEnemy(info->Id, info->IsPositive()) &&
        TortoiseBots::run::AvoidHeldTarget(bot, target))
        return true;
    // A standing Searing Totem picks its next target by itself, so none is set while a held bystander is in its range.
    // A totem already standing is not followed.
    char const* const name = TbSpellHelpers::SpellName(info);
    if (name && std::string_view(name) == "Searing Totem")
        return HeldBystanderInTotemReach(bot);
    bool atTarget = false;
    float radius = 0.0f, reach = 0.0f;
    if (SpellIsCleaveToggle(info->Id, TbSpellHelpers::SpellName(info)))
        reach = 10.0f;
    else if (!GuardedAreaOf(info, atTarget, radius, reach))
        return false;

    WorldObject const* center = OwnAreaCentre(bot, info);    // the standing fire totem for Fire Nova
    if (Pet* pet = bot->GetPet(); pet && pet->HasSpell(info->Id))
        center = pet;
    reach = ChainJumpsReach(info, radius, std::max(reach, UninvolvedReach(info->Id, radius, reach)));
    if (atTarget && dest)
        return ai->HeldRunTargetNear(dest[0], dest[1], dest[2], reach);
    if (atTarget && target)
    {
        float x = target->GetPositionX(), y = target->GetPositionY(), z = target->GetPositionZ();
        if (info->Targets & TARGET_FLAG_DEST_LOCATION)
            ai::AreaSpellGroundPoint(ai, info, target, x, y, z);
        return ai->HeldRunTargetNear(x, y, z, reach);
    }
    return ai->HeldRunTargetNear(center->GetPositionX(), center->GetPositionY(), center->GetPositionZ(), reach);
}

bool BlocksAreaSpell(PlayerbotAI* ai, Player* bot, SpellInfo const* info, Unit* target, bool explicitDst,
    float dstX, float dstY, float dstZ)
{
    if (!ai || !bot || !info)
        return false;
    bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield;
    const CharmedAllyCache& charmed = CharmedAllies(ai, bot);
    if (charmed.count == 0)
        return false;

    // A totem or trap stands at the caster's feet, whatever target flags its summon cast has (CharmYieldPolicy.h
    // CharmedAllyStandingAreaVeto). A player-led group asks GuardedAreaOf below, which knows these spells.
    if (!charmed.playerLed && CharmedAllyStandingAreaYd(info->Id) > 0.0f)
        return StandingAreaReachesCharmed(bot, charmed, keyOn, info->Id);

    char const* const spellName = TbSpellHelpers::SpellName(info);
    bool const cleave = SpellIsCleaveToggle(info->Id, spellName);
    bool const positive = !TortoiseBots::spelltarget::TargetsEnemy(info->Id, info->IsPositive());
    bool areaAtTarget = false;
    float areaRadius = 0.0f;
    float reach = 0.0f;
    bool const enemyArea = !cleave && (charmed.playerLed
        ? GuardedAreaOf(info, areaAtTarget, areaRadius, reach) : EnemyAreaOf(info, areaAtTarget, areaRadius));
    // A chain counts every jump, as the held bystander's guard does.
    if (reach > 0.0f)
        reach = ChainJumpsReach(info, areaRadius, reach);
    // Blizzard, Volley, Rain of Fire and Hurricane show no enemy area in the spell data: they are ground blasts of a known
    // radius, judged from the point the cast lands on (CharmYieldPolicy.h CharmedAllyScriptedAreaVeto).
    bool const scripted = !cleave && CharmedAllyScriptedAreaYd(info->Id) > 0.0f && (info->Targets & TARGET_FLAG_DEST_LOCATION);
    // Fire Nova is a dummy on the shaman: the standing fire totem deals the blast, so it is an area there.
    bool const totemBlast = FiresFromFireTotem(info->Id);
    bool const area = totemBlast || scripted ||
        (!cleave && CharmedAllyBlocksAreaShape(positive, enemyArea, IsEnemyAreaSpell(info)));
    if (!cleave && !area)
        return false;

    bool selfCentred = cleave;
    float x = bot->GetPositionX();
    float y = bot->GetPositionY();
    float z = bot->GetPositionZ();
    if (!cleave)
    {
        if (explicitDst)
        {
            x = dstX;
            y = dstY;
            z = dstZ;
        }
        else if (totemBlast)
        {
            WorldObject const* const centre = OwnAreaCentre(bot, info);
            x = centre->GetPositionX();
            y = centre->GetPositionY();
            z = centre->GetPositionZ();
        }
        else if (info->Targets & TARGET_FLAG_DEST_LOCATION)
        {
            // The point the cast uses (the densest cluster, else the target): the one helper the cast and the crowd-control
            // guard read.
            if (!ai::AreaSpellGroundPoint(ai, info, target, x, y, z))
                selfCentred = true;
        }
        else if (info->Targets & TARGET_FLAG_SOURCE_LOCATION)
            selfCentred = true;
        else
        {
            if (enemyArea && areaAtTarget && target && target != bot)
            {
                x = target->GetPositionX();
                y = target->GetPositionY();
                z = target->GetPositionZ();
            }
            else
                selfCentred = true;
        }
    }

    // What a chain's further jumps add beyond the first circle: an ally counts as that much nearer.
    float const jumpsYd = ChainJumpsReach(info, areaRadius, kCharmedAllyAreaYd) - kCharmedAllyAreaYd;
    for (std::size_t i = 0; i < charmed.count; ++i)
    {
        if (charmed.playerLed)
        {
            Unit* const unit = ai->GetUnit(charmed.protectedUnits[i]);
            if (AttackersValue::PlayerLedCharmedAlly(unit, bot) &&
                CharmedAllyRunningAreaReaches(true, false, unit->GetExactDist2d(x, y), unit->GetPositionZ() - z,
                    cleave || reach <= 0.0f ? kCharmedAllyAreaYd : reach, unit->GetCombatReach()))
                return true;
            continue;
        }
        Player* const member = charmed.members[i];
        if (!member || member->GetMapId() != bot->GetMapId())
            continue;
        float const toPoint = selfCentred ? 0.0f : member->GetDistance(x, y, z) - jumpsYd;
        bool const vetoed = scripted && !selfCentred
            ? CharmedAllyScriptedAreaVeto(keyOn, charmed.breakBelowPct[i] != 0, info->Id, toPoint)
            : CharmedAllyAreaActionVeto(keyOn, charmed.breakBelowPct[i] != 0, cleave, toPoint,
                bot->GetDistance(member) - jumpsYd, selfCentred);
        if (vetoed)
            return true;
    }
    return false;
}
}

namespace ai
{
float CharmedAllyHoldMultiplier::GetValue(Action* action)
{
    return CharmedAllyVeto(ai, bot, action) || GuideHoldVeto(ai, bot, action) ? 0.0f : 1.0f;
}

Unit* GuidePick(PlayerbotAI* ai, Player* bot, Player* player, bool raid) { return GuidePickTarget(ai, bot, player, raid); }

bool GuideHoldsTarget(PlayerbotAI* ai)
{
    Player* const bot = ai ? ai->GetBot() : nullptr;
    bool raid = false;
    Player* const player = bot ? TortoiseBots::run::GuidePlayerOf(bot, &raid) : nullptr;
    return player && !PlayerbotAI::IsHeal(bot) && GuideHoldsUnit(ai, bot, player,
        ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get(), false, raid);
}

void GuideStopHeld(PlayerbotAI* ai)
{
    static std::set<ObjectGuid> parked;     // pets this hold parked; world thread only, as the engines
    Player* const bot = ai ? ai->GetBot() : nullptr;
    if (!bot || !bot->IsInWorld() || !bot->IsAlive())
        return;
    bool raid = false;
    Player* const player = TortoiseBots::run::GuidePlayerOf(bot, &raid);
    if (!player)
    {
        if (parked.erase(bot->GetGUID()))
            ai->RestoreStandLeashPet();
        return;
    }
    if (GuideHoldsUnit(ai, bot, player, bot->GetVictim(), false, raid))
        bot->AttackStop();
    for (CurrentSpellTypes const slot :
        { CURRENT_AUTOREPEAT_SPELL, CURRENT_MELEE_SPELL, CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL })
    {
        Spell* const spell = bot->GetCurrentSpell(slot);
        if (!spell || !spell->m_spellInfo ||
            !TortoiseBots::spelltarget::TargetsEnemy(spell->m_spellInfo->Id, spell->m_spellInfo->IsPositive()))
            continue;
        ObjectGuid const aimed = spell->m_targets.GetUnitTargetGUID();
        if (!aimed.IsEmpty())
        {
            Unit* const target = ObjectAccessor::GetUnit(*bot, aimed);
            if ((raid && GuideRaidTauntHeld(bot, player, spell->m_spellInfo, target, nullptr)) ||
                GuideHoldsUnit(ai, bot, player, target, false, raid, GuideControlSpell(spell->m_spellInfo)))
                bot->InterruptSpell(slot);
        }
    }
    // The pet: the same. A passive pet stays at its owner; the stand leash's own park and release.
    if (Pet* const pet = bot->GetPet())
    {
        Unit* const prey = pet->GetVictim() ? pet->GetVictim()
            : ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        if (!prey || !bot->IsValidAttackTarget(prey) || GuideHoldsUnit(ai, bot, player, prey, false, raid))
        {
            parked.insert(bot->GetGUID());
            ai->ParkPetForStandLeash();
        }
        else if (parked.erase(bot->GetGUID()))
            ai->RestoreStandLeashPet();
    }
}

bool CharmedAllyBlocksSpell(PlayerbotAI* ai, uint32 spellId, Unit* target)
{
    if (!ai || !spellId)
        return false;
    Player* const bot = ai->GetBot();
    if (!bot || !bot->GetGroup())
        return false;
    SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info)
        return false;
    if (HeldBystanderBlocksSpell(ai, bot, info, target, nullptr))
        return true;
    if (GuideHoldsSpell(ai, spellId, target, nullptr))
        return true;
    if (AttackersValue::PlayerLedCharmedAlly(target, bot) && PlayerLedCharmBlocksTargetSpell(info))
        return true;
    if (BlocksAreaSpell(ai, bot, info, target, false, 0.0f, 0.0f, 0.0f))
        return true;
    if (!target || !target->IsPlayer())
        return false;
    bool const keyOn = sPlayerbotAIConfig.dungeonRunCharmYield;
    const CharmedAllyCache& charmed = CharmedAllies(ai, bot);
    if (charmed.playerLed)
        return false;
    for (std::size_t i = 0; i < charmed.count; ++i)
    {
        if (charmed.members[i] != target)
            continue;
        std::uint32_t const breakBelowPct = charmed.breakBelowPct[i];
        bool const positive = !TortoiseBots::spelltarget::TargetsEnemy(info->Id, info->IsPositive());
        bool damageBreakAttackAllowed = false;
        bool singleTargetDamage = false;
        if (breakBelowPct != 0 && !positive)
        {
            Player* const member = charmed.members[i];
            std::uint32_t const healthPct = member->GetMaxHealth()
                ? static_cast<std::uint32_t>(static_cast<std::uint64_t>(member->GetHealth()) * 100u /
                    member->GetMaxHealth())
                : 100u;
            bool const damageDealer = AttackersValue::CharmBreakAttackerRole(bot, member);
            damageBreakAttackAllowed = CharmedAllyMayAttackWithBreak(true, true, false, damageDealer,
                charmed.soleAttacker[i], breakBelowPct, healthPct,
                charmed.expectedAttackers[i], charmed.pendingDamagePct[i]);
            bool const autoRepeat = info->IsAutoRepeatRangedSpell();
            char const* const rawName = TbSpellHelpers::SpellName(info);
            std::string const spellName = rawName ? rawName : "";
            bool const directShape = autoRepeat ||
                CharmedAllyDirectDamageSpellShape(SpellDamageShape(info, spellName));
            singleTargetDamage = CharmedAllyDamageActionShapeAllowed(autoRepeat, directShape,
                healthPct < CharmedAllySoleAttackerBelowPct(breakBelowPct, charmed.expectedAttackers[i],
                    charmed.pendingDamagePct[i]));
        }
        return CharmedAllyAimedActionVeto(keyOn, breakBelowPct != 0, positive, !positive, singleTargetDamage,
            damageBreakAttackAllowed);
    }
    return false;
}

bool CharmedAllyBlocksAreaSpell(PlayerbotAI* ai, uint32 spellId, float x, float y, float z)
{
    if (!ai || !spellId)
        return false;
    Player* const bot = ai->GetBot();
    if (!bot || !bot->GetGroup())
        return false;
    SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info)
        return false;
    float const dst[3] = { x, y, z };
    return HeldBystanderBlocksSpell(ai, bot, info, nullptr, dst) ||
        GuideHoldsSpell(ai, spellId, nullptr, dst) || BlocksAreaSpell(ai, bot, info, nullptr, true, x, y, z);
}

bool PlayerLedCharmBlocksRunningSpell(PlayerbotAI* ai, Spell* spell, bool weaponAttack)
{
    Player* const bot = ai->GetBot();
    Unit* const target = ai->GetUnit(spell->m_targets.GetUnitTargetGUID());
    SpellInfo const* const info = spell->m_spellInfo;
    if (AttackersValue::PlayerLedCharmedAlly(target, bot) && (weaponAttack || PlayerLedCharmBlocksTargetSpell(info)))
        return true;
    if (spell->m_targets.HasDst())
    {
        auto const* dst = spell->m_targets.GetDstPos();
        return BlocksAreaSpell(ai, bot, info, target, true, dst->GetPositionX(), dst->GetPositionY(), dst->GetPositionZ());
    }
    return BlocksAreaSpell(ai, bot, info, target, false, 0.0f, 0.0f, 0.0f);
}

namespace
{
bool BotWieldsWand(Player* bot)
{
    Item* const ranged = bot ? bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED) : nullptr;
    return ranged && ranged->GetTemplate() && ranged->GetTemplate()->GetSubClass() == ITEM_SUBCLASS_WEAPON_WAND;
}

Unit* ActiveSoleBandPossessedTarget(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsAlive() || !bot->GetGroup())
        return nullptr;
    Unit* const target = ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
    if (!target || !target->IsPlayer() || target == bot)
        return nullptr;
    std::uint32_t const breakBelowPct = ai::HeldCharmBreakBelowPct(
        [target](std::uint32_t spellId) { return target->HasAura(spellId); });
    if (!breakBelowPct || !target->GetMaxHealth())
        return nullptr;
    std::uint32_t const healthPct = static_cast<std::uint32_t>(
        static_cast<std::uint64_t>(target->GetHealth()) * 100u / target->GetMaxHealth());
    std::uint32_t const expected = AttackersValue::CharmedAllyExpectedAttackerCount(target, bot);
    std::uint32_t const pending = AttackersValue::CharmedAllyPendingDamagePct(target, bot);
    if (healthPct >= ai::CharmedAllySoleAttackerBelowPct(breakBelowPct, expected, pending))
        return nullptr;
    return AttackersValue::CharmedAllyDamageBreakOpen(target, bot) ? target : nullptr;
}

bool RunningAutoRepeatRanged(Player* bot, Unit* target)
{
    Spell* const repeat = bot ? bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL) : nullptr;
    if (!repeat || !repeat->m_spellInfo || !repeat->m_spellInfo->IsAutoRepeatRangedSpell())
        return false;
    return target && repeat->m_targets.GetUnitTargetGUID() == target->GetGUID();
}
}

bool CharmedAllySoleShootTrigger::IsActive()
{
    Unit* const target = ActiveSoleBandPossessedTarget(ai, bot);
    if (!target)
        return false;
    return BotWieldsWand(bot) && !bot->IsNonMeleeSpellCast(false, true, true) &&
        !RunningAutoRepeatRanged(bot, target);
}

bool CharmedAllySoleAutoShotTrigger::IsActive()
{
    Unit* const target = ActiveSoleBandPossessedTarget(ai, bot);
    if (!target)
        return false;
    return bot->GetClass() == CLASS_HUNTER && ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) &&
        HunterHasLoadedRangedWeapon(ai) && !bot->IsNonMeleeSpellCast(false, true, true) &&
        !RunningAutoRepeatRanged(bot, target);
}

bool CharmedAllySoleMeleeTrigger::IsActive()
{
    Unit* const target = ActiveSoleBandPossessedTarget(ai, bot);
    if (!target)
        return false;
    if (BotWieldsWand(bot))
        return false;
    if (bot->GetClass() == CLASS_HUNTER && ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) &&
        HunterHasLoadedRangedWeapon(ai))
        return false;
    return bot->GetVictim() != target || !bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING);
}
}
