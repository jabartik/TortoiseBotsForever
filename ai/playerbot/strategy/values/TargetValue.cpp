
#include "playerbot/playerbot.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/FankrissGauntletPolicy.h"
#include "TargetValue.h"
#include "ObjectAccessor.h"
#include "playerbot/policy/combat/CcAreaGuardPolicy.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"
#include "playerbot/policy/combat/IgnoreMobPolicy.h"
#include "playerbot/policy/combat/AutoCcPolicy.h"
#include "CcMarkHoldPolicy.h"
#include "PeriodicDamageAura.h"

#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "AoeValues.h"
#include "PossibleAttackTargetsValue.h"
#include "RtiTargetValue.h"
#include "Unit.h"
#include "LastMovementValue.h"
#include "playerbot/strategy/values/Formations.h"
#include "host/TbCombatClockPure.h"
#include "host/TbGuidKey.h"
#include "playerbot/GroupMembers.h"
#include "host/TbIgnore.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunPlan.h"
#include "runtime/BossPlanQuery.h"
#include "TargetChangeNote.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <ctime>
#include <map>
#include <mutex>

using namespace ai;

namespace
{
    std::string TargetGuidHex(ObjectGuid const& guid)
    {
        if (guid.IsEmpty())
            return "none";
        char buffer[40];
        std::snprintf(buffer, sizeof(buffer), "%016llX%016llX", static_cast<unsigned long long>(guid.GetRawValue(1)),
            static_cast<unsigned long long>(guid.GetRawValue(0)));
        return buffer;
    }

    std::string TargetUnitLabel(Unit* unit)
    {
        return unit ? std::to_string(unit->GetEntry()) + ":" + TargetGuidHex(unit->GetGUID()) : "none";
    }

    Player* AssistedTankForNote(PlayerbotAI* ai, Player* bot, Group* group)
    {
        if (!ai || !bot || !group)
            return nullptr;
        PlayerbotAIStorage& storage = PlayerbotAIStorage::Instance();
        Player* master = ai->GetMaster();
        if (master && master != bot && master->GetGroup() == group && !storage.GetAI(master) &&
            PlayerbotAI::IsTank(master))
            return master;
        for (Player* member : LiveGroupMembers(group))
            if (member && storage.GetAI(member) && PlayerbotAI::IsTank(member))
                return member;
        return nullptr;
    }
}

void ai::NoteTargetPick(PlayerbotAI* ai, TargetPickNote& last, Unit* target, targetchange::TargetPick pick)
{
    if (!ai || !target || !TortoiseBots::run::TargetEventsWanted())
        return;
    ObjectGuid const guid = target->GetGUID();
    if (guid == last.guid)
        return;
    std::string const newLabel = TargetUnitLabel(target);
    Player* const bot = ai->GetBot();
    if (bot && TortoiseBots::run::BotInLiveRun(bot))
    {
        Group* const group = bot->GetGroup();
        ObjectGuid const skullGuid = group ? group->GetTargetIcon(7) : ObjectGuid();
        Player* const tank = AssistedTankForNote(ai, bot, group);
        ObjectGuid const explicitGuid = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
        std::string const why = "bot=" + std::string(bot->GetName()) + " old=" +
            (last.guid.IsEmpty() ? std::string("none") : last.label) + " new=" + newLabel + " rule=" +
            targetchange::RuleName(pick) + " skull=" + TargetGuidHex(skullGuid) + " tank=" +
            (tank ? std::string(tank->GetName()) + ":" + TargetGuidHex(tank->GetGUID()) : std::string("none")) +
            " explicit=" + TargetGuidHex(explicitGuid);
        // Not written (its second is not over): `last` stays, so the next look writes the change from the same old target.
        if (!TortoiseBots::run::NoteTargetChange(bot, targetchange::PickKind(pick), target->GetEntry(), why))
            return;
    }
    last.guid = guid;
    last.label = newLabel;
}

namespace
{
    std::mutex g_autoCcHoldsLock;
    ai::autocc::AutoCcHolds g_autoCcHolds;
    // The last time any reservation was confirmed: every target pick asks, and outside a crowd-controlled fight the
    // answer needs no lock.
    std::atomic<std::uint32_t> g_autoCcConfirmedMs{ 0 };

    uint64 GroupKey(Group* group)
    {
        return group ? TortoiseBots::guid::Key(group->GetGUID()) : 0;
    }
}

bool ai::autocc::FindReservation(Group* group, Unit* mob, AutoCcHold& hold)
{
    if (!group || !mob)
        return false;
    if (WorldTimer::getMSTimeDiff(g_autoCcConfirmedMs.load(std::memory_order_relaxed), WorldTimer::getMSTime()) >
        HoldFreshMs)
        return false;
    {
        std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
        AutoCcHold const* const found = g_autoCcHolds.Find(TortoiseBots::guid::Key(mob->GetGUID()), GroupKey(group),
            WorldTimer::getMSTime());
        if (!found)
            return false;
        hold = *found;
    }
    for (uint8 icon = 0; icon < 8; ++icon)
        if (group->GetTargetIcon(icon) == mob->GetGUID())
            return false;
    return true;
}

bool ai::autocc::ReservedBy(Player* caster, Unit* mob)
{
    AutoCcHold hold;
    return caster && FindReservation(caster->GetGroup(), mob, hold) &&
        hold.caster == TortoiseBots::guid::Key(caster->GetGUID());
}

std::uint64_t ai::autocc::ReservedMob(Player* caster)
{
    std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
    return g_autoCcHolds.MobOf(TortoiseBots::guid::Key(caster->GetGUID()), WorldTimer::getMSTime());
}

bool ai::autocc::ReservesAnother(Player* caster, Unit* mob)
{
    std::uint64_t const reserved = ReservedMob(caster);
    return reserved && reserved != TortoiseBots::guid::Key(mob->GetGUID());
}

bool ai::autocc::Reserve(Player* caster, Unit* mob)
{
    std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
    g_autoCcConfirmedMs.store(WorldTimer::getMSTime(), std::memory_order_relaxed);
    return g_autoCcHolds.Take(TortoiseBots::guid::Key(caster->GetGUID()), TortoiseBots::guid::Key(mob->GetGUID()),
        GroupKey(caster->GetGroup()), WorldTimer::getMSTime());
}

void ai::autocc::ReservationLanded(Player* caster, Unit* mob, std::uint32_t leftMs)
{
    std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
    g_autoCcConfirmedMs.store(WorldTimer::getMSTime(), std::memory_order_relaxed);
    g_autoCcHolds.Landed(TortoiseBots::guid::Key(caster->GetGUID()), TortoiseBots::guid::Key(mob->GetGUID()), leftMs,
        WorldTimer::getMSTime());
}

void ai::autocc::ReleaseReservation(Player* caster, bool auraUp)
{
    std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
    g_autoCcHolds.Release(TortoiseBots::guid::Key(caster->GetGUID()), WorldTimer::getMSTime(), auraUp);
}

std::uint8_t ai::autocc::ReservationBreaks(Unit* mob)
{
    std::lock_guard<std::mutex> guard(g_autoCcHoldsLock);
    return g_autoCcHolds.Breaks(TortoiseBots::guid::Key(mob->GetGUID()), WorldTimer::getMSTime());
}

Unit* TargetValue::FindTarget(FindTargetStrategy* strategy)
{
    std::list<ObjectGuid> attackers = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = ai->GetUnit(*i);
        // The cached candidate list may predate the Fankriss pull.
        if (!unit || IgnoreFankrissGauntlet(bot, unit))
            continue;

        ThreatManager &threatManager = sServerFacade.GetThreatManager(unit);
        strategy->CheckAttacker(unit, &threatManager);
    }

    return strategy->GetResult();
}

Unit* TargetValue::GetExplicitAttackTarget()
{
    ObjectGuid guid = AI_VALUE(ObjectGuid, "explicit attack target");
    if (guid.IsEmpty())
        return nullptr;

    Unit* target = ai->GetUnit(guid);
    // An explicit order carries the walk to the target with it, so it stays valid
    // out to the order range, not just the background sight distance. The bot closes
    // the distance through the combat reach chain after accepting the order.
    // A run's own order (kill-first focus) does not stick to an all-immune unit; a player's order does.
    if (!target || PossibleAttackTargetsValue::LeftAsImmune(target, bot) || !PossibleAttackTargetsValue::IsValid(target,
            bot, sPlayerbotAIConfig.reactDistance, false, false))
        return nullptr;

    return target;
}

namespace
{
    class FindLastCcTargetStrategy : public FindNonCcTargetStrategy
    {
    public:
        FindLastCcTargetStrategy(PlayerbotAI* ai) : FindNonCcTargetStrategy(ai) {}

        void CheckAttacker(Unit* attacker, ThreatManager* /*threatManager*/) override
        {
            if (result || !attacker || attacker->IsPlayer() || !sServerFacade.IsAlive(attacker))
                return;
            // Only a mark that is already fighting: never open on a marked
            // mob of an unpulled pack.
            if (!sServerFacade.IsInCombat(attacker))
                return;
            if (IsCcMark(attacker))
                result = attacker;
        }
    };

    // The hold window (CcMarkHoldSeconds) lives in CcMarkHoldPolicy.h.
    // A mob running in may be a few yards outside the CC spell's range.
    constexpr float CcGraceRangeSlack = 5.0f;
    // Cast-time CC a CC bot opens with on its mark (Sap and traps cannot
    // hit a mob that is already fighting).
    char const* const GraceCcSpells[] = { "polymorph", "shackle undead", "hibernate", "banish", "turn undead",
        "fear", "scare beast" };

    // Seconds since the creature entered combat, -1 when it is not in combat. The first question about a creature in
    // combat starts its clock, and a question that finds it out of combat drops it.
    time_t CombatTime(Creature const* creature)
    {
        static std::mutex lock;
        static TortoiseBots::CombatClock clock;
        if (!creature)
            return time_t(-1);
        bool const inCombat = creature->IsInCombat() && creature->IsAlive();
        uint64 const key = TortoiseBots::guid::Key(creature->GetGUID());
        std::lock_guard<std::mutex> guard(lock);
        return time_t(clock.Observe(key, inCombat, time(nullptr)));
    }

    struct AuraOfType
    {
        SpellInfo const* spell;
        uint32 effIndex;           // the effect of the spell this aura carries
        Unit* caster;              // the unit that cast it, null when gone
    };

    // Calls fn(AuraOfType const&) for each aura of that type on the unit; fn returns true to stop. True when it stopped.
    // The legacy readers visit only the first three effect slots.
    template <class Fn>
    bool ForEachAuraOfType(Unit const* unit, AuraType type, Fn&& fn)
    {
        for (AuraEffect const* effect : unit->GetAuraEffectsByType(type))
        {
            if (!effect)
                continue;
            if (effect->GetEffIndex() >= 3)
                continue;
            AuraOfType const view{ effect->GetSpellInfo(), effect->GetEffIndex(), effect->GetCaster() };
            if (fn(view))
                return true;
        }
        return false;
    }

    // The ground point a cast was aimed at; false when it has none.
    bool SpellGroundDestination(Spell const* spell, float& x, float& y, float& z)
    {
        if (!spell->m_targets.HasDst())
            return false;
        auto const* dst = spell->m_targets.GetDstPos();
        x = dst->GetPositionX();
        y = dst->GetPositionY();
        z = dst->GetPositionZ();
        return true;
    }
}

Unit* TargetValue::FindLastCcTarget()
{
    FindLastCcTargetStrategy strategy(ai);
    // "possible attack targets" drops stunned/rooted/feared mobs while a
    // free one is left, so the tournaments returning nothing does not mean
    // only marks are left; check the raw attackers first.
    if (!strategy.OnlyCcMarksLeft())
        return nullptr;
    return FindTarget(&strategy);
}

bool FindNonCcTargetStrategy::OnlyCcMarksLeft(Unit* except)
{
    Player* bot = ai->GetBot();
    std::list<ObjectGuid> attackers = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    // Live enemies seen, `except` included: an empty list is not "only marks
    // left" (CcOnlyMarksLeft).
    int seen = 0;
    // A crowd-controlled mark in its fight-start window opened the fight
    // (the order's own sheep pulled it alone): not the end of one (CcOpeningHold).
    bool openingHold = false;
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !sServerFacade.IsAlive(unit))
            continue;
        if (unit == except)
        {
            ++seen;
            continue;
        }
        // Same filter "possible attack targets" applies before its CC strip
        // (ignoreCC = true): crowd-controlled mobs stay in.
        if (!PossibleAttackTargetsValue::IsValid(unit, bot, sPlayerbotAIConfig.sightDistance, true, false))
            continue;
        ++seen;
        if (!IsCcMark(unit))
            return CcOnlyMarksLeft(seen, true);
        if (!openingHold && IsCrowdControlled(ai, unit))
            if (Creature* creature = unit->ToCreature())
                openingHold = CcOpeningHold(true, static_cast<long>(CombatTime(creature)));
    }
    return CcOnlyMarksLeft(seen, false, openingHold);
}

bool CcGuard::OnlyMarksLeftCached()
{
    if (onlyMarksLeft < 0)
        onlyMarksLeft = OnlyCcMarksLeft() ? 1 : 0;
    return onlyMarksLeft == 1;
}

bool CcGuard::IsHeldCcMark(Unit* unit)
{
    if (!unit || !IsCcTarget(unit))
        return false;
    return !OnlyMarksLeftCached();
}

bool CcGuard::IsOwnReadyCcMark(Unit* unit)
{
    // Cheap test first: only this bot's own mark or reserved mob qualifies.
    if (!unit || (ai->GetAiObjectContext()->GetValue<Unit*>("rti cc target")->Get() != unit &&
        !autocc::ReservedBy(ai->GetBot(), unit)))
        return false;
    return IsCcBotReadyFor(ai, ai->GetBot(), unit);
}

bool ai::AreaSpellGroundPoint(PlayerbotAI* botAi, SpellInfo const* spellInfo, Unit* target, float& x, float& y, float& z)
{
    if (!botAi || !spellInfo || !(spellInfo->Targets & TARGET_FLAG_DEST_LOCATION))
        return false;
    Player* const bot = botAi->GetBot();
    WorldPosition const aoe = botAi->GetAiObjectContext()->GetValue<WorldPosition>("aoe position")->Get();
    bool const hasTarget = target && bot && target->GetGUID() != bot->GetGUID();
    return AreaGroundPoint(aoe.x, aoe.y, aoe.z, hasTarget, hasTarget ? target->GetPositionX() : 0.0f,
        hasTarget ? target->GetPositionY() : 0.0f, hasTarget ? target->GetPositionZ() : 0.0f, x, y, z);
}

bool CcGuard::AreaSpellBlockedAt(float x, float y, float z, float radius, SpellInfo const* spell)
{
    Player* const bot = ai->GetBot();
    if (!bot || !bot->IsInWorld() || radius <= 0.0f)
        return false;
    if (IgnoredMobNearPoint(x, y, z, radius))
        return true;
    if (BreakableCcNear(x, y, z, bot->GetMapId(), radius))
        return true;
    uint32 const mapId = bot->GetMapId();
    return ProtectedEnemyNearImpl(
        [x, y, mapId, radius](Unit* unit)
        {
            return unit->GetMapId() == mapId && unit->GetExactDist2d(x, y) <= radius + unit->GetCombatReach();
        },
        [z](Unit* unit) { return unit->GetPositionZ() - z; },
        radius, true, nullptr, spell);
}

bool CcGuard::IgnoredMobNearPoint(float x, float y, float z, float blastRadius)
{
    Player* const bot = ai->GetBot();
    if (!bot)
        return false;
    std::list<ObjectGuid> const possible =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    for (ObjectGuid const& guid : possible)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetMapId() != bot->GetMapId())
            continue;
        if (!TortoiseBots::i13::IsIgnored(bot, unit->GetGUID()) || PossibleAttackTargetsValue::IgnoredMobAttacksParty(unit, bot))
            continue;
        if (ai::AoEBlockedByIgnored(blastRadius, bot->GetDistance(unit), unit->GetExactDist(x, y, z)))
            return true;
    }
    return false;
}

bool CcGuard::ProtectedEnemyNear(WorldObject* center, float radius, bool includeMarks, Unit* skip,
    SpellInfo const* spell)
{
    if (!center)
        return false;
    return ProtectedEnemyNearImpl(
        [center, radius](Unit* unit) { return center->IsWithinDistInMap(unit, radius, false); },
        [center](Unit* unit) { return unit->GetPositionZ() - center->GetPositionZ(); },
        radius, includeMarks, skip, spell);
}

bool CcGuard::ProtectedEnemyNearImpl(std::function<bool(Unit*)> inReach, std::function<float(Unit*)> heightOf, float radius,
    bool includeMarks, Unit* skip, SpellInfo const* spell)
{
    Player* bot = ai->GetBot();
    std::list<ObjectGuid> attackers = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        // An area spell does not reach another floor: the same height bound the mark icons get below.
        if (!unit || !CcGuardCountsUnit(unit == skip) || !sServerFacade.IsAlive(unit) ||
            !inReach(unit) || (spell && !CcMarkInAreaCylinder(true, radius, heightOf(unit))))
            continue;
        // Cheapest test first; each later one only runs when the earlier
        // ones did not already protect the unit.
        bool const breakable = PossibleAttackTargetsValue::HoldsBreakableCc(ai, unit, bot);
        bool const held = !breakable && includeMarks && IsHeldCcMark(unit);
        // This bot's own mark, which it will (re)CC: never splash it, held
        // or free (build 11: the mage's own Flamestrike hit its Moon mob).
        bool const ownMark = !breakable && !held && IsOwnReadyCcMark(unit);
        if (CcAreaSpellBlocked(breakable, held, ownMark, ownMark && OnlyMarksLeftCached()))
            return true;
    }
    // A mark the party means to crowd-control need not be fighting yet: before
    // its pack is pulled it carries no threat on this bot, so "attackers" never
    // lists it, and a burst over it starts the fight the party opens with a
    // sheep (Blast Wave's opening burst on the pack next to the Moon mob). A
    // crowd-control order gives the mark to one bot and clears `rti cc` on the
    // others (TbCc.cpp ApplyCcOrder), so this bot's own assignment cannot see
    // it: the group's CC-mark icons are walked instead, one of which the order
    // always sets.
    Group* const group = bot->GetGroup();
    if (!group)
        return false;
    for (uint8 index = 0; index < 8; ++index)
    {
        ObjectGuid const guid = group->GetTargetIcon(index);
        if (guid.IsEmpty())
            continue;
        Unit* unit = ai->GetUnit(guid);
        // A raid mark can sit on an ally (a Moon on a party member): judge it
        // by what this bot's area can hit, the same test the core's enemy-area
        // selector applies (WorldObject::IsValidAttackTarget). A friendly mark
        // fails it; an attackable neutral mob the pack has not engaged yet
        // passes it, and the blast would hit that mob all the same. It must
        // also stand inside the blast's cylinder: a mark on another floor is
        // horizontally close but out of vertical reach.
        if (!unit || !CcGuardCountsUnit(unit == skip) || !sServerFacade.IsAlive(unit) ||
            !CcMarkInAreaCylinder(inReach(unit), radius, heightOf(unit)) ||
            !CcMarkIconHoldsArea(IsCcMark(unit), bot->IsValidAttackTarget(unit, spell)))
            continue;
        // Same verdicts as for an in-list mark, except that an untouched mark
        // stays held even while only marks fight elsewhere: that release ends
        // re-CC for the fight in progress, not a burst over a second pack.
        bool const held = includeMarks &&
            CcMarkBlocksArea(IsCcTarget(unit), sServerFacade.IsInCombat(unit), OnlyMarksLeftCached());
        bool const ownMark = IsOwnReadyCcMark(unit);
        if (CcAreaSpellBlocked(false, held, ownMark, ownMark && OnlyMarksLeftCached()))
            return true;
    }
    return false;
}

bool CcGuard::ReadyCcMarkNear(WorldObject* center, float radius)
{
    Group* group = ai->GetBot()->GetGroup();
    if (!center || !group)
        return false;
    // Once only CC marks are left they are killed, not CC'd: Blade Flurry
    // is allowed again. Checked once, before the scan (the cached answer
    // does not change inside it).
    if (OnlyMarksLeftCached())
        return false;
    std::list<ObjectGuid> attackers = ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get();
    for (ObjectGuid const& guid : attackers)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !sServerFacade.IsAlive(unit) || !center->IsWithinDistInMap(unit, radius, false) ||
            !IsCcMark(unit))
            continue;
        Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
        for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
        {
            Player* player = ObjectAccessor::FindPlayer(itr->guid);
            if (!player || !sServerFacade.IsAlive(player) || !ai->IsSafe(player) ||
                player->GetMapId() != unit->GetMapId())
                continue;
            PlayerbotAI* memberAi = PlayerbotAIStorage::Instance().GetAI(player);
            if (memberAi && (PAI_VALUE(Unit*, "rti cc target") == unit || autocc::ReservedBy(player, unit)) &&
                IsCcBotReadyFor(memberAi, player, unit))
                return true;
        }
    }
    return false;
}

bool FindNonCcTargetStrategy::IsCrowdControlled(PlayerbotAI* ai, Unit* unit)
{
    if (!unit)
        return false;
    return PossibleAttackTargetsValue::HoldsBreakableCc(ai, unit, ai->GetBot()) ||
        sServerFacade.IsFeared(unit) || ai->HasAura("banish", unit);
}

bool FindNonCcTargetStrategy::IsCrowdControlledForDamage(PlayerbotAI* ai, Unit* unit)
{
    if (!ai || !unit)
        return false;
    Player* bot = ai->GetBot();
    if (!bot || PossibleAttackTargetsValue::HasIgnoreCCRti(unit, bot))
        return false;
    return PossibleAttackTargetsValue::HasBreakableCC(unit, bot) ||
        PossibleAttackTargetsValue::HasUnBreakableCC(unit, bot) ||
        ai->HasAura("banish", unit);
}

bool FindNonCcTargetStrategy::SkipsCrowdControlledTarget(PlayerbotAI* ai, Unit* unit)
{
    if (!IsCrowdControlledForDamage(ai, unit))
        return false;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get())
    {
        Unit* other = ai->GetUnit(guid);
        if (!other || other == unit || !other->IsAlive())
            continue;
        if (!IsCrowdControlledForDamage(ai, other))
            return true;
    }
    return false;
}

bool FindNonCcTargetStrategy::IsCcSpell(SpellInfo const* info)
{
    if (!info)
        return false;
    uint32 const ccMask = (1 << (MECHANIC_POLYMORPH - 1)) | (1 << (MECHANIC_BANISH - 1)) |
        (1 << (MECHANIC_FEAR - 1)) | (1 << (MECHANIC_SLEEP - 1)) | (1 << (MECHANIC_KNOCKOUT - 1)) |
        (1 << (MECHANIC_SHACKLE - 1));
    return (uint32(info->GetAllEffectsMechanicMask() >> 1) & ccMask) != 0;
}

bool FindNonCcTargetStrategy::IsCastingCcAt(Unit* caster, Unit* target)
{
    Spell* spell = caster ? caster->GetCurrentSpell(CURRENT_GENERIC_SPELL) : nullptr;
    if (!spell || !spell->m_spellInfo)
        return false;
    // Compare guids: the caster's cached unit-target pointer can point at a unit the map freed this tick.
    if (spell->m_targets.GetUnitTargetGUID() != (target ? target->GetGUID() : ObjectGuid()))
        return false;
    return IsCcSpell(spell->m_spellInfo);
}

bool CcGuard::PartyDotOn(Unit* unit)
{
    if (!unit)
        return false;
    Player* const bot = ai->GetBot();
    Group* const group = bot->GetGroup();
    for (uint32 const type : kPeriodicDamageAuraTypes)
        if (ForEachAuraOfType(unit, static_cast<AuraType>(type), [&](AuraOfType const& aura)
        {
            Unit* const caster = aura.caster;
            if (!caster)
                return false;
            Player* const owner = caster->GetCharmerOrOwnerPlayerOrPlayerItself();
            return owner && (owner == bot || (group && group->IsMember(owner->GetGUID())));
        }))
            return true;
    return false;
}

bool CcGuard::IsCcMarkedUnit(Unit* unit)
{
    return unit && IsCcMark(unit);
}

bool CcGuard::IsCrowdControlledUnit(Unit* unit)
{
    return unit && IsCrowdControlled(ai, unit);
}

bool CcGuard::BreakableCcNear(float x, float y, float z, uint32 mapId, float radius)
{
    Player* const bot = ai->GetBot();
    std::list<ObjectGuid> const possible =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    return ai::AnyBreakableCcInArea(possible,
        [this](ObjectGuid const& guid) { return ai->GetUnit(guid); },
        [](Unit* unit) { return unit->IsAlive(); },
        [](Unit* unit, uint32 map) { return unit->GetMapId() == map; },
        // The core's enemy-area shape, not a 3D distance: a sheep on the stairs
        // can be inside the horizontal and vertical limits while its
        // straight-line distance exceeds the radius.
        // A unit that wanders while held (polymorph and the other confuse effects) gets the wider 5 yd margin.
        [](Unit* unit, float px, float py, float pz, float radius)
        {
            bool const wanders = ai::CcWanders(unit->IsPolymorphed(), unit->HasAuraType(SPELL_AURA_MOD_CONFUSE));
            return ai::CcUnitInAreaReach(unit->GetExactDist2d(px, py),
                unit->GetPositionZ() - pz, radius, unit->GetCombatReach(), wanders);
        },
        [this, bot](Unit* unit) { return PossibleAttackTargetsValue::HoldsBreakableCc(ai, unit, bot); },
        mapId, x, y, z, radius);
}

bool CcGuard::AreaSpellBlocked(WorldObject* center, float radius, SpellInfo const* spell)
{
    if (!center || !center->IsInWorld() || radius <= 0.0f)
        return false;
    // Cheapest first: the ignore list is a small walk, the breakable-CC scan
    // one list pass, the held-mark scan the attackers with per-unit aura tests.
    if (IgnoredMobNear(center, radius))
        return true;
    if (BreakableCcNear(center, radius))
        return true;
    return ProtectedEnemyNear(center, radius, true, nullptr, spell);
}

bool CcGuard::BreakableCcNear(WorldObject* center, float radius)
{
    if (!center || !center->IsInWorld() || radius <= 0.0f)
        return false;
    return BreakableCcNear(center->GetPositionX(), center->GetPositionY(), center->GetPositionZ(),
        center->GetMapId(), radius);
}

bool CcGuard::IgnoredMobNear(WorldObject* blastCenter, float blastRadius)
{
    Player* const bot = ai->GetBot();
    if (!bot || !blastCenter)
        return false;
    // The same wide list the crowd-control scan reads: a listed mob attacks
    // nobody, so it is missing from "attackers".
    std::list<ObjectGuid> const possible =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    for (ObjectGuid const& guid : possible)
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetMapId() != bot->GetMapId())
            continue;
        // A listed mob attacking the party is fought, not left alone: it guards nothing.
        if (!TortoiseBots::i13::IsIgnored(bot, unit->GetGUID()) || PossibleAttackTargetsValue::IgnoredMobAttacksParty(unit, bot))
            continue;
        if (ai::AoEBlockedByIgnored(blastRadius, bot->GetDistance(unit), blastCenter->GetDistance(unit)))
            return true;
    }
    return false;
}

namespace
{
// Where the running channel's blast stands and how far it reaches: the same area function the cast-start guard judged
// (GuardedAreaOf), at the ground destination the cast was given or the unit a chain jumps from. False when the spell has no
// enemy area.
bool RunningAreaOf(Player* bot, Spell const* spell, float& x, float& y, float& z, uint32& mapId, float& radius, float& reach)
{
    if (!bot || !spell || !spell->m_spellInfo)
        return false;
    bool atTarget = false;
    if (!ai::GuardedAreaOf(spell->m_spellInfo, atTarget, radius, reach))
        return false;
    x = bot->GetPositionX();
    y = bot->GetPositionY();
    z = bot->GetPositionZ();
    mapId = bot->GetMapId();
    if (atTarget)
    {
        // Where the effect runs: the ground destination the cast was given, or
        // the unit a chain jumps from (a chain has no destination).
        if (!SpellGroundDestination(spell, x, y, z))
        {
            // The cached unit-target pointer is refreshed only in the caster's next Spell::update: resolve the guid the
            // cast holds, and a target that already left the world leaves the area at the bot's own position.
            ObjectGuid const targetGuid = spell->m_targets.GetUnitTargetGUID();
            Unit* const target = !targetGuid.IsEmpty() ? ObjectAccessor::GetUnit(*bot, targetGuid) : nullptr;
            if (target)
            {
                x = target->GetPositionX();
                y = target->GetPositionY();
                z = target->GetPositionZ();
                mapId = target->GetMapId();
            }
        }
    }
    return true;
}

// One watch per bot: a channel is looked at between ticks, so the state outlives one trigger call. The map is guarded
// because the continent and instance updates run on concurrent thread pools; the lock never covers a game call.
std::mutex& AreaChannelWatchMutex()
{
    static std::mutex mutex;
    return mutex;
}

std::map<uint64, ai::AreaChannelWatch>& AreaChannelWatches()
{
    static std::map<uint64, ai::AreaChannelWatch> watches;
    return watches;
}
}

bool CcGuard::FightsGroup(Unit* unit)
{
    Player* const bot = ai->GetBot();
    if (!unit || !bot)
        return false;
    // The bot, the group and the master (who need not be grouped with it).
    std::list<Player*> party{ bot };
    if (Group* const group = bot->GetGroup())
        for (Player* member : LiveGroupMembers(group))
            if (member != bot)
                party.push_back(member);
    Player* const master = ai->GetMaster();
    if (master && std::find(party.begin(), party.end(), master) == party.end())
        party.push_back(master);
    return ai::AnyOfPartyUnits(party,
        [](Player* member, auto&& fn)
        {
            if (member->IsInWorld())
                for (Unit* controlled : member->m_Controlled)
                    fn(controlled);
        },
        [unit](Unit* mine)
        {
            return mine->IsInWorld() && mine->GetMapId() == unit->GetMapId() &&
                (unit->GetVictim() == mine || unit->GetThreatManager().GetThreat(mine) > 0.0f);
        });
}

bool CcGuard::UninvolvedEnemyNear(float x, float y, float z, float reach, SpellInfo const* spell, bool spareNeutral,
    float coneDegrees, float faceX, float faceY, float chainSourceReach, bool requireSight)
{
    Player* const bot = ai->GetBot();
    if (!bot || !bot->IsInWorld() || reach <= 0.0f)
        return false;
    std::list<ObjectGuid> const possible =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    uint32 const mapId = bot->GetMapId();
    return ai::AnyUninvolvedEnemyInArea(possible,
        [this, bot, spell, x, y, z, mapId, reach, coneDegrees, faceX, faceY, chainSourceReach, requireSight]
        (ObjectGuid const& guid, ai::AreaEnemyFacts& f)
        {
            Unit* const unit = ai->GetUnit(guid);
            if (!unit || unit->GetMapId() != mapId)
                return false;
            // Cheap tests first: the area, then the unit's kind, then the group's fight, then the attack test.
            f.horizontalDistance = unit->GetExactDist2d(x, y);
            f.heightDifference = unit->GetPositionZ() - z;
            f.combatReach = unit->GetCombatReach();
            f.chainSourceReach = chainSourceReach;
            if (!ai::SpellHitsUnit(f.horizontalDistance, f.heightDifference, reach, f.combatReach, chainSourceReach) ||
                !ai::InCone(faceX, faceY, unit->GetPositionX() - x, unit->GetPositionY() - y, coneDegrees,
                    unit->GetCombatReach()))
                return false;
            Creature* const creature = unit->ToCreature();
            f.alive = unit->IsAlive();
            f.critter = creature && creature->GetCreatureType() == CREATURE_TYPE_CRITTER;
            f.totem = unit->IsTotem();
            f.trigger = creature && creature->IsTrigger();
            f.unselectable = unit->HasUnitFlag(static_cast<UnitFlags>(0x02000000u /* UNIT_FLAG_NOT_SELECTABLE */)) ||
                unit->HasUnitFlag(static_cast<UnitFlags>(UNIT_FLAG_UNINTERACTIBLE)) ||
                unit->HasUnitFlag(static_cast<UnitFlags>(UNIT_FLAG_NOT_ATTACKABLE_1));
            f.petOrGuardian = unit->IsPet() || unit->HasUnitTypeMask(UNIT_MASK_GUARDIAN) || !unit->GetOwnerGUID().IsEmpty();
            f.playerControlled = unit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;
            if (!ai::IsUninvolvedEnemy(f))
                return false;
            f.fightsGroup = FightsGroup(unit);
            if (f.fightsGroup)
                return false;
            f.attackable = bot->IsValidAttackTarget(unit, spell) &&
                (!requireSight || bot->IsWithinLOSInMap(unit, LINEOFSIGHT_ALL_CHECKS));
            f.neutral = !bot->IsHostileTo(unit);
            return true;
        },
        reach, spareNeutral);
}

bool CcGuard::UninvolvedEnemyInSwingReach()
{
    Player* const bot = ai->GetBot();
    if (!bot || !ai::UninvolvedVetoApplies(true, ai->IsTank(bot)))
        return false;
    // The copied swing is a melee chain from the caster.
    return UninvolvedEnemyNear(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
        float(ATTACK_DISTANCE) + ai::kAreaUninvolvedMarginYd, nullptr, false, 0.0f, 0.0f, 0.0f, bot->GetCombatReach());
}

bool CcGuard::AreaChannelStop(Spell const* spell, uint32 minimum)
{
    Player* const bot = ai->GetBot();
    float x = 0.0f, y = 0.0f, z = 0.0f, radius = 0.0f, reach = 0.0f;
    uint32 mapId = 0;
    if (!RunningAreaOf(bot, spell, x, y, z, mapId, radius, reach))
        return false;

    ai::AreaChannelWatch watch;
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    uint32 now;
    {
        std::lock_guard<std::mutex> lock(AreaChannelWatchMutex());
        auto& watches = AreaChannelWatches();
        now = WorldTimer::getMSTime();
        static uint32 lastPruneMs = 0;
        if (now - lastPruneMs >= ai::kAreaChannelStaleMs)
        {
            lastPruneMs = now;
            for (auto it = watches.begin(); it != watches.end();)
            {
                if (now - it->second.lastLookMs > ai::kAreaChannelStaleMs)
                    it = watches.erase(it);
                else
                    ++it;
            }
        }
        auto const it = watches.find(key);
        if (it != watches.end())
            watch = it->second;
    }
    SpellInfo const* const info = spell->m_spellInfo;
    bool const stop = ai::AreaChannelShouldStop(watch, info->Id, now, [this, info, x, y, z, mapId, radius, reach, minimum]()
    {
        ai::AreaChannelLook look;
        look.ccInReach = BreakableCcNear(x, y, z, mapId, ai::AreaChannelCcReach(reach));
        if (look.ccInReach)
            return look;
        look.fightingEnemyInside = FightingInArea(info, x, y, z, mapId, radius, minimum) >= minimum;
        return look;
    }, ai->OrderedChannelSpared(spell));
    {
        std::lock_guard<std::mutex> lock(AreaChannelWatchMutex());
        auto& watches = AreaChannelWatches();
        if (stop)
            watches.erase(key);
        else
            watches[key] = watch;
    }
    return stop;
}

uint32 CcGuard::FightingInArea(SpellInfo const* info, float x, float y, float z, uint32 mapId, float radius, uint32 enough)
{
    Player* const bot = ai->GetBot();
    // The unit's own reach counts, as the core's area test adds it.
    std::list<ObjectGuid> const possible =
        ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("possible targets no los")->Get();
    uint32 count = 0;
    for (ObjectGuid const& guid : possible)
    {
        Unit* const unit = ai->GetUnit(guid);
        if (!unit || !unit->IsAlive() || unit->GetMapId() != mapId)
            continue;
        if (!ai::SpellHitsUnit(unit->GetExactDist2d(x, y), unit->GetPositionZ() - z, radius, unit->GetCombatReach()))
            continue;
        bool const playerControlled = unit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;
        if (ai::CountsAsFightingInChannel(playerControlled, playerControlled && bot->IsValidAttackTarget(unit, info),
                !playerControlled && FightsGroup(unit)) &&
            !AoeCountValue::ImmuneToAreaSpell(bot, unit, info) && ++count >= enough)
            break;
    }
    return count;
}

bool CcGuard::RunningAreaEnemies(Spell const* spell, uint32 enough, unsigned& enemies, bool& ccInReach)
{
    float x = 0.0f, y = 0.0f, z = 0.0f, radius = 0.0f, reach = 0.0f;
    uint32 mapId = 0;
    if (!RunningAreaOf(ai->GetBot(), spell, x, y, z, mapId, radius, reach))
        return false;
    ccInReach = BreakableCcNear(x, y, z, mapId, ai::AreaChannelCcReach(reach));
    enemies = FightingInArea(spell->m_spellInfo, x, y, z, mapId, radius, enough);
    return true;
}

bool CcGuard::GroupCastsCcAt(Unit* unit)
{
    Group* group = unit ? ai->GetBot()->GetGroup() : nullptr;
    if (!group)
        return unit && IsCastingCcAt(ai->GetBot(), unit);
    for (Group::MemberSlotList::const_iterator itr = group->GetMemberSlots().begin(); itr != group->GetMemberSlots().end(); ++itr)
    {
        Player* player = ObjectAccessor::FindPlayer(itr->guid);
        if (player && player->GetMapId() == unit->GetMapId() && IsCastingCcAt(player, unit))
            return true;
    }
    return false;
}

bool FindNonCcTargetStrategy::IsCcTarget(Unit* attacker)
{
    // Mark first: the protection test only runs for the one or two marks.
    return IsCcMark(attacker) && IsCcProtected(attacker);
}

bool FindNonCcTargetStrategy::IsCcProtected(Unit* unit)
{
    // CcMarkHeld is monotone: fill the cheap facts first and stop as soon
    // as the mark is held.
    CcMarkHoldState state;
    state.crowdControlled = IsCrowdControlled(ai, unit);
    // A mark of an unpulled pack stays untouched until the pull.
    state.inCombat = sServerFacade.IsInCombat(unit);
    if (CcMarkHeld(state))
        return true;

    Group* group = ai->GetBot()->GetGroup();
    if (!group)
        return false;

    Creature* creature = unit->ToCreature();
    if (creature)
        state.combatSeconds = static_cast<long>(CombatTime(creature));
    bool const inWindow = state.combatSeconds >= 0 && state.combatSeconds <= CcMarkHoldSeconds;
    // A reserved mob waits from its reservation, not from its first combat second: an add can be picked late.
    autocc::AutoCcHold hold;
    bool const reserved = autocc::FindReservation(group, unit, hold) && !hold.landed &&
        WorldTimer::getMSTime() - hold.waitingSinceMs <= autocc::HoldLandMs;

    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player* player = ObjectAccessor::FindPlayer(itr->guid);
        if (!player || !sServerFacade.IsAlive(player) || !ai->IsSafe(player) || player->GetMapId() != unit->GetMapId())
            continue;

        // The sheep is on its way: do not hit (or drop the target of) the
        // mob under a group member's CC cast bar.
        state.ccCastBarOnIt = IsCastingCcAt(player, unit);

        // Start of the fight: the mark's CC bot gets the hold window to
        // land the first CC if it can CC the mob now.
        if (inWindow)
        {
            PlayerbotAI* memberAi = PlayerbotAIStorage::Instance().GetAI(player);
            state.ccBotReady = memberAi && PAI_VALUE(Unit*, "rti cc target") == unit &&
                IsCcBotReadyFor(memberAi, player, unit);
        }

        if (CcMarkHeld(state))
            return true;
        if (reserved && hold.caster == TortoiseBots::guid::Key(player->GetGUID()) &&
            IsCcBotReadyFor(PlayerbotAIStorage::Instance().GetAI(player), player, unit))
            return true;
    }

    return false;
}

bool FindNonCcTargetStrategy::IsCcBotReadyFor(PlayerbotAI* memberAi, Player* player, Unit* unit)
{
    // The CC bot: "cc" on, knows a cast-time CC spell that fits the mob's
    // creature type, off cooldown, and within its spell range (+ slack for
    // a mob running in). The caller checks that the mark is its "rti cc
    // target".
    if (!memberAi || !player || !unit || !memberAi->HasStrategy("cc", BotState::BOT_STATE_COMBAT))
        return false;
    if (!player->IsWithinDistInMap(unit, memberAi->GetRange("spell") + CcGraceRangeSlack))
        return false;
    for (char const* spellName : GraceCcSpells)
    {
        uint32 spellId = PAI_VALUE2(uint32, "spell id", spellName);
        if (!spellId || !memberAi->HasSpell(spellId) || player->GetSpellHistory()->HasCooldown(spellId))
            continue;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!info || (info->TargetCreatureType && !(info->TargetCreatureType & unit->GetCreatureTypeMask())))
            continue;
        // Never hold a mark for a CC the creature type rules reject
        // (Hibernate on a humanoid, ...): the failed cast must not block DPS.
        ai::autocc::Spell const ccSpell = ai::autocc::SpellFromName(spellName);
        if (!ai::autocc::SpellFitsCreature(ccSpell, unit->GetCreatureType()))
            continue;
        std::uint32_t const kind = ai::autocc::SpellPermissionKind(ccSpell);
        if (kind != 0 && ((memberAi->GetCcDeniedMask() | TortoiseBots::bossplan::DeniedCc(memberAi, unit)) & kind) != 0)
            continue;
        return true;
    }
    return false;
}

bool FindNonCcTargetStrategy::IsCcMark(Unit* attacker)
{
    Group* group = ai->GetBot()->GetGroup();
    if (group)
    {
        autocc::AutoCcHold hold;
        if (autocc::FindReservation(group, attacker, hold))
            return true;

        Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
        for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
        {
            Player *player = ObjectAccessor::FindPlayer(itr->guid);
            if (!player || !sServerFacade.IsAlive(player) || !ai->IsSafe(player))
                continue;

            if (PlayerbotAIStorage::Instance().GetAI(player))
            {
                if (PAI_VALUE(Unit*,"rti cc target") == attacker)
                    return true;

                std::string rti = PAI_VALUE(std::string,"rti cc");
                int index = RtiTargetValue::GetRtiIndex(rti);
                if (index != -1)
                {
                    ObjectGuid const guid = group->GetTargetIcon(index);
                    if (!guid.IsEmpty() && attacker->GetGUID() == guid)
                        return true;
                }
            }
        }

        ObjectGuid const guid = group->GetTargetIcon(4);
        if (!guid.IsEmpty() && attacker->GetGUID() == guid)
            return true;
    }

    return false;
}

void FindTargetStrategy::GetPlayerCount(Unit* creature, int* tankCount, int* dpsCount)
{
    Player* bot = ai->GetBot();
    if (tankCountCache.find(creature) != tankCountCache.end())
    {
        *tankCount = tankCountCache[creature];
        *dpsCount = dpsCountCache[creature];
        return;
    }

    *tankCount = 0;
    *dpsCount = 0;

    Unit::AttackerSet attackers(creature->getAttackers());
    for (std::set<Unit*>::const_iterator i = attackers.begin(); i != attackers.end(); i++)
    {
        Unit* attacker = *i;
        if (!attacker || !sServerFacade.IsAlive(attacker) || attacker == bot)
            continue;

        Player* player = dynamic_cast<Player*>(attacker);
        if (!player)
            continue;

        if (ai->IsTank(player))
            (*tankCount)++;
        else
            (*dpsCount)++;
    }

    tankCountCache[creature] = *tankCount;
    dpsCountCache[creature] = *dpsCount;
}

TravelTarget* LeaderTravelTargetValue::Calculate()
{
    TravelTarget* target = AI_VALUE(TravelTarget*, "travel target");
    if (target && ai::TbTravelSuppressesGroupMovement(target->IsTbPinned()))
        return target;

    Player* player = ai->GetGroupMaster();
    if (!player || player == bot || !PlayerbotAIStorage::Instance().GetAI(player) || !ai->IsSafe(player))
        return target;

    if (bot->GetGroup() && !ai->IsGroupLeader())
        if (!(ai->HasStrategy("follow", BotState::BOT_STATE_NON_COMBAT) ||
            ai->HasStrategy("wander", BotState::BOT_STATE_NON_COMBAT)) &&
            !ai->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) &&
            !ai->HasStrategy("guard", BotState::BOT_STATE_NON_COMBAT))
            return target;

     TravelTarget* leaderTarget = PAI_VALUE(TravelTarget*, "travel target");

     if (!leaderTarget)
         return target;

     return leaderTarget;
}

WorldPosition LastLongMoveValue::Calculate()
{
    LastMovement& lastMove = *context->GetValue<LastMovement&>("last movement");

    if (lastMove.lastPath.empty())
        return WorldPosition();

    return lastMove.lastPath.GetBack();
}

WorldPosition HomeBindValue::Calculate()
{
    return WorldPosition(bot->m_homebind);
}

std::string HomeBindValue::Format()
{
    WorldPosition pos = this->Calculate();
    return chat->formatWorldPosition(pos);
}

void PullTargetValue::Set(Unit* unit)
{
    guid = unit ? unit->GetGUID() : ObjectGuid();
}

Unit* PullTargetValue::Get()
{
    Unit* unit = nullptr;
    if (!guid.IsEmpty())
    {
        unit = ObjectAccessor::GetUnit(*bot, guid);
    }

    return unit;
}

Unit* FollowTargetValue::Calculate()
{
    Unit* followTarget = AI_VALUE(GuidPosition, "manual follow target").GetUnit(bot->GetInstanceId());
    if (followTarget == nullptr)
    {
        Formation* formation = AI_VALUE(Formation*, "formation");
        if (formation && !formation->GetTargetName().empty())
        {
            followTarget = AI_VALUE(Unit*, formation->GetTargetName());
        }
        else
        {
            followTarget = AI_VALUE(Unit*, "master target");
        }
    }

    return followTarget;
}

Unit* ClosestAttackerTargetingMeTargetValue::Calculate()
{
    Unit* result = nullptr;
    float closest = 9999.0f;

    const std::list<ObjectGuid>& attackers = AI_VALUE(std::list<ObjectGuid>, "attackers targeting me");
    for (const ObjectGuid& attackerGuid : attackers)
    {
        Unit* attacker = ai->GetUnit(attackerGuid);
        if (attacker)
        {
            const float distance = bot->GetDistance(attacker);
            if (distance < closest)
            {
                closest = distance;
                result = attacker;
            }
        }
    }

    return result;
}

std::list<ObjectGuid> FriendlyManualTargetsValue::Get()
{
    value.remove_if([&](const ObjectGuid& playerGuid)
    {
        Unit* player = ai->GetUnit(playerGuid);
        if (ai->IsSafe(player))
        {
            Player* playerTarget = dynamic_cast<Player*>(player);
            if (playerTarget && IsInGroup_Helper(bot, playerTarget))
            {
                return false;
            }
        }

        return true;
    });

    return value;
}

std::list<ObjectGuid> FriendlyManualTargetsValue::LazyGet()
{
    return Get();
}
