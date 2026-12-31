
#include "playerbot/playerbot.h"
#include "InterruptTargetValue.h"

#include <algorithm>
#include <map>
#include <string_view>
#include "TargetValue.h"
#include "CcMarkHoldPolicy.h"
#include "playerbot/policy/combat/InterruptRotationPolicy.h"
#include "playerbot/DungeonPlanMgr.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/strategy/warrior/WarriorGapCloser.h"
#include "playerbot/WarriorWwStancePolicy.h"
#include "playerbot/BossTacticsMgr.h"
#include "host/TbGuidKey.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbPartyCombat.h"
#include "host/run/TbRunPlan.h"
#include "GroupMembers.h"
#include "AttackersValue.h"
#include "PossibleAttackTargetsValue.h"
#include "runtime/policy/class/PaladinStunPolicy.h"

using namespace ai;
using tbhost::CastsAtParty;

namespace
{
    // The interrupt spells a party member can rank with: every spell the
    // engine's interrupt rows cast, except Hammer of Justice and Bash (the paladin and the bear
    // stun only when no kick is ready, CastStunPick). A member is ranked by the best one it knows,
    // whichever class it is, so the party's rotation covers hunters, warlocks,
    // paladins and the racial interrupts too, not just the order-setter's own
    // spell.
    char const* const kKickerSpells[] = {"shield bash", "pummel", "kick", "counterspell", "earth shock",
        "silence", "spell lock", "scatter shot", "death coil", "repentance",
        "arcane torrent", "intercept"};

    // Whether the member's active strategies carry the interrupt row for this
    // spell. A trigger handler's action name is the spell's, except the shaman
    // earth shock row, which is named after its target. A bot whose row is not
    // attached never casts the kick, so it must not hold the party's cast.
    bool InterruptRowActive(PlayerbotAI* memberAi, char const* spellName)
    {
        Engine* engine = memberAi->GetEngineByState(BotState::BOT_STATE_COMBAT);
        if (!engine)
            return false;
        if (engine->HasTriggerAction(spellName))
            return true;
        return engine->HasTriggerAction(std::string(spellName) + " on interrupt target");
    }

    // Whether the member can fire this interrupt at the cast right now. Off
    // cooldown is not enough: a form/stance requirement (Bash outside bear
    // form), a silence or stun, a cast already in progress or a row the bot's
    // strategy does not hold all refuse the cast, and the picked member would
    // only hold the party's cast until its claim ran out.
    // `aboutToCount`: a global cooldown or a cast under way does not make him unready.
    bool InterruptKickerCanCast(PlayerbotAI* memberAi, uint32 spellId, char const* spellName, Unit* castUnit,
        bool aboutToCount)
    {
        if (!InterruptRowActive(memberAi, spellName))
            return false;
        // Range and facing are the reach check's business; this probe asks only
        // whether the cast itself would be refused.
        SpellCastResult check = SPELL_CAST_OK;
        if (memberAi->CanCastSpell(spellId, castUnit, 0, true, nullptr, true, false, false, &check))
            return true;
        return aboutToCount && (check == SPELL_FAILED_NOT_READY || check == SPELL_FAILED_SPELL_IN_PROGRESS);
    }

    bool OtherPartyInterruptReady(Player* shaman, Unit* enemy)
    {
        for (Player* member : LiveGroupMembers(shaman->GetGroup()))
        {
            if (member == shaman || !member->IsAlive() || !member->IsInWorld() ||
                member->GetMap() != shaman->GetMap() || !member->IsWithinLOSInMap(enemy, LINEOFSIGHT_ALL_CHECKS))
                continue;
            PlayerbotAI* const memberAi = GET_PLAYERBOT_AI(member);
            if (!memberAi || memberAi->IsRealPlayer(member))
            {
                if (tbhost::PlayerInterruptReady(member, enemy))
                    return true;
                continue;
            }
            if (memberAi->HasStrategy("passive", BotState::BOT_STATE_COMBAT) || WaitForAttackStrategy::ShouldWait(memberAi))
                continue;
            for (char const* name : kKickerSpells)
            {
                auto* const context = memberAi->GetAiObjectContext();
                std::string_view const spell(name);
                if (spell == "earth shock")
                    continue;
                bool const pure = spell == "kick" || spell == "pummel" || spell == "shield bash" || spell == "counterspell";
                if (!pure && memberAi->HasStrategy("threat", BotState::BOT_STATE_COMBAT) &&
                    context->GetValue<bool>("trigger active", "high threat")->Get())
                    continue;
                uint32 const id = context->GetValue<uint32>("spell id", name)->Get();
                if (!id || !sServerFacade.IsSpellReady(member, id) ||
                    !memberAi->IsInterruptableSpellCasting(enemy, name, true) ||
                    InterruptKeptBack(memberAi, name, enemy))
                    continue;
                if (InterruptRowActive(memberAi, name) &&
                    memberAi->CanCastSpell(id, enemy, 0, true, nullptr, false))
                    return true;
            }
        }
        return false;
    }

    // A warrior whose Pummel the core refuses for the stance alone and who would swap for it (#210). Without him here
    // nobody takes a listed cast when he is the only interrupter.
    bool PummelReadyAfterSwap(PlayerbotAI* memberAi, Player* member, uint32 spellId, char const* spellName,
        Unit* castUnit)
    {
        if (std::string(spellName) != "pummel" || !InterruptRowActive(memberAi, spellName))
            return false;
        SpellCastResult check = SPELL_CAST_OK;
        if (memberAi->CanCastSpell(spellId, castUnit, 0, true, nullptr, true, false, false, &check) ||
            check != SPELL_FAILED_ONLY_SHAPESHIFT)
            return false;
        return WarriorPummelsAfterSwap(memberAi->HasSpell("berserker stance"), memberAi->IsTank(member),
            sPlayerbotAIConfig.warriorTankKeptRage,
            memberAi->GetAiObjectContext()->GetValue<uint8>("rage", "self target")->Get(),
            WarriorTacticalMasteryRank(memberAi, member));
    }

    // One member's best interrupt at the moment the order is latched: the
    // widest reach of its interrupt spells, whether any of them is off
    // cooldown, and the distance to the cast the order is about.
    // Whether the spell stops a cast without a stun: an interrupt effect, a silence or a confuse.
    bool InterruptsWithoutStunSpell(uint32 spellId)
    {
        SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        return info && (info->HasEffect(SPELL_EFFECT_INTERRUPT_CAST) || info->HasAura(SPELL_AURA_MOD_SILENCE) ||
            info->HasAura(SPELL_AURA_MOD_CONFUSE));
    }

    // `stunsCount` false: a stun-only spell is no interrupt of the member's (AiPlayerbot.InterruptAllowStun off).
    // `mustStopCast`: only a spell that stops the cast `reference` has up now counts.
    InterruptKicker KickerOf(Player* member, Player* self, char const* ownSpell, Unit* reference, bool stunsCount,
        bool mustStopCast, bool spareEarthShock)
    {
        InterruptKicker kicker;
        kicker.guid = tbhost::GuidKey(member->GetGUID());
        PlayerbotAI* memberAi = GET_PLAYERBOT_AI(member);
        if (!memberAi)
            return kicker;

        bool hasInterrupt = false;
        float reach = 0.0f;          // the widest interrupt the member knows
        float readyReach = 0.0f;     // the widest one that is off cooldown right now
        bool swapReady = false;      // a kick that waits for a stance swap only
        float swapReach = 0.0f;
        auto readSpell = [&](char const* name)
        {
            if (!name || !*name || (spareEarthShock && std::string_view(name) == "earth shock") ||
                !memberAi->HasSpell(name))
                return;
            uint32 const id = memberAi->GetAiObjectContext()->GetValue<uint32>("spell id", name)->Get();
            if (!id)
                return;
            if (!stunsCount && !InterruptsWithoutStunSpell(id))
                return;
            if (mustStopCast && !memberAi->IsInterruptableSpellCasting(reference, name, true))
                return;
            // AiPlayerbot.InterruptKeepForListed: he will not spend it on this cast.
            if (mustStopCast && InterruptKeptBack(memberAi, name, reference))
                return;
            hasInterrupt = true;
            float spellRange = 0.0f;
            memberAi->GetSpellRange(name, &spellRange);
            if (spellRange > reach)
                reach = spellRange;
            if (!sServerFacade.IsSpellReady(member, id))
                return;
            if (!InterruptKickerCanCast(memberAi, id, name, reference, mustStopCast))
            {
                if (PummelReadyAfterSwap(memberAi, member, id, name, reference))
                {
                    swapReady = true;
                    swapReach = spellRange;
                }
                return;
            }
            kicker.ready = true;
            if (spellRange > readyReach)
                readyReach = spellRange;
        };
        if (member == self)
            readSpell(ownSpell);
        for (char const* name : kKickerSpells)
            readSpell(name);
        if (!hasInterrupt)
            return InterruptKicker();
        if (!kicker.ready && swapReady)
        {
            kicker.ready = true;
            kicker.needsSwap = true;
            readyReach = swapReach;
        }

        kicker.distance = sServerFacade.GetDistance2d(member, reference);
        // In reach means the spell that is actually ready can hit the caster:
        // a melee kick off cooldown does not make a member at 25 yards a pick.
        kicker.inRange = kicker.distance <= std::max(ATTACK_DISTANCE, kicker.ready ? readyReach : reach);
        return kicker;
    }

    // Every living party member that can interrupt, ranked against the cast
    // the rotation is about. Called once per fight, by the first bot to see a
    // listed cast. Only members of the same map instance are read: the ids of
    // two instances of one map are equal while their units live on different
    // update threads.
    std::vector<InterruptKicker> BuildKickers(Player* bot, char const* ownSpell, Unit* reference,
        bool stunsCount = true, bool mustStopCast = false, bool spareEarthShock = false)
    {
        std::vector<InterruptKicker> kickers;
        Group* group = bot->GetGroup();
        if (!group || !reference)
            return kickers;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member || !member->IsInWorld() || !member->IsAlive() || member->GetMap() != bot->GetMap())
                continue;
            bool const spare = spareEarthShock && member->GetClass() == CLASS_SHAMAN &&
                OtherPartyInterruptReady(member, reference);
            InterruptKicker const kicker = KickerOf(member, bot, ownSpell, reference, stunsCount, mustStopCast, spare);
            if (kicker.guid)
                kickers.push_back(kicker);
        }
        return kickers;
    }

    // The start clock of the unit's current cast bar, or kInterruptNoAge. A
    // channel counts its duration down while GetCastTime holds the pre-channel
    // cast time, so the channeled slot is timed by the spell's duration.
    uint32 CastStartOf(Unit* unit, uint32 nowMs)
    {
        Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || !cast->m_spellInfo)
            cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (!cast || !cast->m_spellInfo)
            return kInterruptNoAge;
        uint32 const total = cast->getState() == SPELL_STATE_CHANNELING
            ? cast->m_spellInfo->CalcDuration(unit) : cast->GetCastTime();
        return InterruptCastStartMs(total, cast->GetTimer(), nowMs);
    }

    // The cast on the unit's live bar (preparing or channeling): the core's cast id and, for `seen=`, the bar's start clock.
    bool ReadLiveCast(Unit* unit, uint32 nowMs, ObjectGuid& castId, uint32& startMs)
    {
        auto live = [](Spell const* spell)
        {
            return spell && spell->m_spellInfo &&
                (spell->getState() == SPELL_STATE_PREPARING || spell->getState() == SPELL_STATE_CHANNELING);
        };
        Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!live(cast))
            cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (!live(cast))
            return false;
        uint32 const total = cast->getState() == SPELL_STATE_CHANNELING
            ? cast->m_spellInfo->CalcDuration(unit) : cast->GetCastTime();
        castId = cast->m_castId;
        startMs = InterruptCastStartMs(total, cast->GetTimer(), nowMs);
        return true;
    }

    reaction::Role KickRole(Player* bot)
    {
        return PlayerbotAI::IsTank(bot) ? reaction::Role::Tank
            : (PlayerbotAI::IsHeal(bot) ? reaction::Role::Healer : reaction::Role::Dps);
    }

    // Whether a hand-authored ai_boss_tactic interrupt row governs this caster,
    // and whether it names the current cast. A caster with any such row is the
    // hand's: the plan list is not consulted for it.
    void ReadHandInterruptRows(Player* bot, Unit* caster, uint32 castId, bool& handRowForCaster, bool& handRowListed)
    {
        handRowForCaster = false;
        handRowListed = false;
        BossTacticTable const& table = GetBossTactics();
        std::vector<BossTacticRow> const* rows = table.Rows(bot->GetMapId(), caster->GetEntry());
        if (!rows)
            return;
        for (BossTacticRow const& row : *rows)
        {
            if (row.kind != BossTacticKind::Interrupt || TacticSubjectEntry(row) != caster->GetEntry())
                continue;
            handRowForCaster = true;
            if (row.spellId == castId)
                handRowListed = true;
        }
    }
}

void PlayerbotAI::NoteReactionKickPick(Unit* target)
{
    uint32 const nowMs = WorldTimer::getMSTime();
    ObjectGuid castId;
    uint32 startMs = reaction::kNoCastStart;
    if (target && ReadLiveCast(target, nowMs, castId, startMs))
        m_reactionKick.OnPick(nowMs, target->GetGUID(), castId, startMs, KickRole(bot), reaction::GlobalReactionAggregator());
}

ObjectGuid PlayerbotAI::ReactionCastId(Unit* target) const
{
    ObjectGuid castId;
    uint32 startMs = reaction::kNoCastStart;
    if (target)
        ReadLiveCast(target, WorldTimer::getMSTime(), castId, startMs);
    return castId;
}

void PlayerbotAI::NoteReactionKick(Unit* target, ObjectGuid const& castId, bool landed)
{
    if (target)
        m_reactionKick.OnKick(WorldTimer::getMSTime(), target->GetGUID(), castId, landed, KickRole(bot),
            reaction::GlobalReactionAggregator());
}

void PlayerbotAI::TickReactionKicks(reaction::Role role)
{
    if (!m_reactionKick.Pending())
        return;
    uint32 const nowMs = WorldTimer::getMSTime();
    m_reactionKick.OnTurnEnd(bot->IsInCombat(), bot->IsAlive(), role, reaction::GlobalReactionAggregator(),
        [this, nowMs](ObjectGuid const& guid, ObjectGuid& castId)
        {
            Unit* unit = GetUnit(guid);
            uint32 startMs = reaction::kNoCastStart;
            return unit && unit->IsAlive() && ReadLiveCast(unit, nowMs, castId, startMs);
        });
}

bool ai::PartyInterruptPassesThreat(PlayerbotAI* ai, CastInterruptSpellAction* action)
{
    if (!action)
        return false;
    std::string const& spell = action->GetSpellName();
    bool const pure = spell == "kick" || spell == "pummel" || spell == "shield bash" || spell == "counterspell";
    if ((!pure && spell != "earth shock") || !TortoiseBots::aoe::PlayerLedDungeon(ai->GetBot()))
        return false;
    Unit* const enemy = action->GetTarget();
    return CastsAtParty(ai, enemy) && action->StopsCastOf(enemy) &&
        (pure || !OtherPartyInterruptReady(ai->GetBot(), enemy));
}

bool ai::PartyKickReady(PlayerbotAI* ai, Unit* unit)
{
    for (InterruptKicker const& kicker : BuildKickers(ai->GetBot(), "", unit, false, true))
        if (kicker.ready && !kicker.needsSwap && kicker.inRange)
            return true;
    return false;
}

Unit* ai::CastStunPick(PlayerbotAI* ai, char const* stunSpell)
{
    Player* const bot = ai->GetBot();
    AiObjectContext* const context = ai->GetAiObjectContext();
    uint32 const spellId = context->GetValue<uint32>("spell id", stunSpell)->Get();
    if (!spellId || !sServerFacade.IsSpellReady(bot, spellId))
        return nullptr;

    Unit* const current = context->GetValue<Unit*>("current target")->Get();
    bool const isTank = ai->IsTank(bot);
    Group* const group = bot->GetGroup();
    auto castsAtMember = [&](Unit* unit)
    {
        Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast)
            cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        if (!cast)
            return false;
        ObjectGuid const victim = cast->m_targets.GetUnitTargetGUID();
        return victim == bot->GetGUID() || (group && group->IsMember(victim));
    };

    CcGuard ccGuard(ai);
    auto takes = [&](Unit* unit)
    {
        if (!unit || !unit->IsAlive() || !TortoiseBots::CastStunConsiders(unit == current, isTank,
                castsAtMember(unit), !unit->IsCreature() || unit->IsInCombat()))
            return false;
        // A stun counts here whatever AiPlayerbot.InterruptAllowStun says; the immune and every boss are refused.
        if (!ai->IsInterruptableSpellCasting(unit, stunSpell, true, true))
            return false;
        if (!CcEnemyHealerPickAllowed(ccGuard.IsHeldCcMark(unit)) ||
            AttackersValue::CharmedAllyForbidsHarmful(unit, bot) || !ai->CanCastSpell(spellId, unit, 0, true))
            return false;
        // One stopper a cast, and the party's kicks go first.
        if (group && BuffClaimRegistry::IsClaimedByOther(bot->GetGUID(), unit->GetGUID(), InterruptClaimKey()))
            return false;
        return !PartyKickReady(ai, unit);
    };

    Unit* picked = takes(current) ? current : nullptr;
    if (!picked && isTank)
    {
        for (ObjectGuid const& guid : context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get())
        {
            Unit* unit = ai->GetUnit(guid);
            if (unit != current && takes(unit))
            {
                picked = unit;
                break;
            }
        }
    }
    return picked;
}

bool ai::InterruptKeptBack(PlayerbotAI* ai, std::string const& interruptSpell, Unit* unit)
{
    if (!sPlayerbotAIConfig.interruptKeepForListed || !unit)
        return false;
    Player* bot = ai->GetBot();
    Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
    if (!cast || !cast->m_spellInfo)
        cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
    // A heal or a control cast is always worth a kick.
    if (cast && cast->m_spellInfo && (PlayerbotAI::IsHealSpell(cast->m_spellInfo) ||
        FindNonCcTargetStrategy::IsCcSpell(cast->m_spellInfo)))
        return false;
    uint32 const castId = cast && cast->m_spellInfo ? cast->m_spellInfo->Id : 0;
    bool handRowForCaster = false, handRowListed = false;
    ReadHandInterruptRows(bot, unit, castId, handRowForCaster, handRowListed);
    DungeonPlan const* plan = TortoiseBots::run::PlanOfMember(bot);
    if (MustInterruptCast(handRowForCaster, handRowListed, plan && PlanInterruptListed(plan->interruptSpells, castId)))
        return false;
    // The listed casters of this fight: enemies with a hand interrupt row, casting or not.
    CcGuard ccGuard(ai);
    std::vector<ListedCaster> casters;
    std::map<uint64, Unit*> units;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        Unit* other = ai->GetUnit(guid);
        if (!other || !other->IsAlive())
            continue;
        ReadHandInterruptRows(bot, other, 0, handRowForCaster, handRowListed);
        if (!handRowForCaster)
            continue;
        uint64 const key = tbhost::GuidKey(other->GetGUID());
        // Held by crowd control, not by a short stun: he casts again within seconds of that.
        casters.push_back({ key, other->HasUnitState(UNIT_STATE_CONFUSED) ||
            other->HasBreakableByDamageCrowdControlAura() || ccGuard.IsHeldCcMark(other) });
        units[key] = other;
    }
    uint64 const reserve = FightReserve(casters, [&](uint64 caster)
    {
        return InterruptReserveKicker(
            BuildKickers(bot, interruptSpell.c_str(), units[caster], sPlayerbotAIConfig.interruptAllowStun));
    });
    return reserve && InterruptKeptForListed(false, true, tbhost::GuidKey(bot->GetGUID()), reserve);
}

Unit* InterruptTargetValue::Calculate()
{
    std::string const interruptSpell = qualifier;
    if (interruptSpell.empty())
        return NULL;

    // A bot whose interrupt is on cooldown must neither pick nor claim a
    // cast: the claim would sit for seconds and suppress the ready
    // teammate's priority pick.
    uint32 const interruptId = AI_VALUE2(uint32, "spell id", interruptSpell);
    if (!interruptId || !sServerFacade.IsSpellReady(bot, interruptId))
        return NULL;

    // Interrupt reach: the interrupt spell's own range, floored at melee
    // distance - combat-reach spells (Kick, Shield Bash, Pummel, Bash)
    // report a bare reach here, and their actions are melee ones at
    // ATTACK_DISTANCE. A self-cast AoE (Arcane Torrent) reports no range:
    // reach as far as its widest effect radius instead.
    float range = ATTACK_DISTANCE;
    float spellRange;
    if (ai->GetSpellRange(interruptSpell, &spellRange))
    {
        if (spellRange > range)
            range = spellRange;
        else if (spellRange <= 0)
        {
            if (SpellInfo const* info = sSpellMgr->GetSpellInfo(interruptId, DIFFICULTY_NONE))
            {
                for (size_t i = 0, n = std::min<size_t>(3, info->GetEffects().size()); i < n; ++i)
                {
                    if (SpellRadiusEntry const* radiusEntry = info->GetEffects()[i].TargetARadiusEntry)
                        if (radiusEntry->Radius > range)
                            range = radiusEntry->Radius;
                }
            }
        }
    }

    CcGuard ccGuard(ai);
    // Also the all-immune units the list left out: an interrupt without damage (Counterspell) lands on them.
    std::list<ObjectGuid> const attackers = PossibleAttackTargetsValue::WithImmune(ai);

    bool const orderOn = sPlayerbotAIConfig.dungeonRunInterruptOrder;
    DungeonPlan const* plan = orderOn ? TortoiseBots::run::PlanOfMember(bot) : nullptr;
    Group* group = bot->GetGroup();
    uint64 const groupKey = group ? tbhost::GuidKey(group->GetGUID()) : 0;
    uint64 const selfKey = tbhost::GuidKey(bot->GetGUID());
    uint32 const nowMs = WorldTimer::getMSTime();
    bool const inCombat = bot->IsInCombat();

    // Spell Lock is the pet's cast through another action, which reports no kick: its picks are not measured.
    bool const measured = sPlayerbotAIConfig.reactionMetrics && interruptSpell != "spell lock";

    // Pass 1 (order on only): is a listed cast reachable, and which one the
    // rotation should act on? Claims are ignored here: the rotation decides
    // who may take it.
    Unit* listed = NULL;
    uint32 listedSpell = 0;
    uint32 listedStart = kInterruptNoAge;
    if (orderOn)
    {
        for (ObjectGuid const& guid : attackers)
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || !unit->IsAlive() || sServerFacade.GetDistance2d(bot, unit) > range)
                continue;
            if (!ai->IsInterruptableSpellCasting(unit, interruptSpell, true))
                continue;
            if (!CcEnemyHealerPickAllowed(ccGuard.IsHeldCcMark(unit)))
                continue;
            // A charmed group member's cast is never interrupted, listed or not
            // (AiPlayerbot.DungeonRunCharmYield, and a damage-break Possess ally either way).
            if (AttackersValue::CharmedAllyForbidsHarmful(unit, bot))
                continue;
            Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
            if (!cast || !cast->m_spellInfo)
                cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
            uint32 const castId = cast && cast->m_spellInfo ? cast->m_spellInfo->Id : 0;
            bool handRowForCaster = false, handRowListed = false;
            ReadHandInterruptRows(bot, unit, castId, handRowForCaster, handRowListed);
            bool const planListed = plan && PlanInterruptListed(plan->interruptSpells, castId);
            if (!MustInterruptCast(handRowForCaster, handRowListed, planListed))
                continue;
            listed = unit;
            listedSpell = castId;
            listedStart = CastStartOf(unit, nowMs);
            break;
        }
    }

    // The run-level rotation: the first ALIVE member of the fight's order whose
    // kick is READY takes the listed cast at once; a dead or cooling-down one
    // passes it on. The other members leave the listed cast to that kicker and
    // keep their own kicks for a cast nobody lists (the pick below).
    bool rotationHandled = false;
    if (listed && groupKey)
    {
        bool const spareEarthShock = TortoiseBots::aoe::PlayerLedDungeon(bot) && CastsAtParty(ai, listed);
        std::vector<InterruptKicker> const kickers = BuildKickers(bot, interruptSpell.c_str(), listed,
            true, false, spareEarthShock);
        uint64 const targetKey = tbhost::GuidKey(listed->GetGUID());
        // The cast instance first: the pick skips the members whose claim on
        // THIS cast already ran out unconfirmed.
        InterruptRotationRegistry::ObserveListedCast(groupKey, targetKey, listedSpell, listedStart, nowMs);
        uint64 const designated = InterruptRotationRegistry::PickKicker(groupKey, targetKey, listedSpell,
            inCombat, nowMs, kickers);
        bool selfSwaps = false;
        for (InterruptKicker const& kicker : kickers)
            if (kicker.guid == selfKey)
                selfSwaps = kicker.needsSwap;
        // The order needs a fight: out of combat the listed cast keeps the old
        // claim rule, as it did before the rotation.
        rotationHandled = inCombat;
        // The kick is recorded when the action's cast succeeds (the value is
        // recalculated many times per cast, most of them not a kick).
        if (designated == selfKey &&
            InterruptRotationRegistry::ClaimKick(groupKey, targetKey, listedSpell, selfKey, nowMs, selfSwaps))
        {
            if (measured)
                ai->NoteReactionKickPick(listed);
            return listed;
        }
    }

    Unit* best = NULL;
    int bestTier = 0;
    for (std::list<ObjectGuid>::const_iterator i = attackers.begin(); i != attackers.end(); ++i)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit || !unit->IsAlive())
            continue;

        if (sServerFacade.GetDistance2d(bot, unit) > range)
            continue;

        if (!ai->IsInterruptableSpellCasting(unit, interruptSpell, true))
            continue;

        // AiPlayerbot.InterruptKeepForListed: kept for a listed cast.
        if (InterruptKeptBack(ai, interruptSpell, unit))
            continue;

        // A held CC mark (Moon or "rti cc", in its hold window or under a
        // CC cast bar) is the CC bot's: Kick and Shield Bash deal damage,
        // and the walk to it drags the bot onto the mark.
        if (!CcEnemyHealerPickAllowed(ccGuard.IsHeldCcMark(unit)))
            continue;

        // A cast that sleeps, fears, sheep-shackles or heals someone
        // outranks a plain damage cast.
        Spell* cast = unit->GetCurrentSpell(CURRENT_GENERIC_SPELL);
        if (!cast || !cast->m_spellInfo)
            cast = unit->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
        uint32 const castId = cast && cast->m_spellInfo ? cast->m_spellInfo->Id : 0;
        bool const priority = cast && cast->m_spellInfo &&
            (PlayerbotAI::IsHealSpell(cast->m_spellInfo) ||
             FindNonCcTargetStrategy::IsCcSpell(cast->m_spellInfo));
        bool listedCast = false;
        if (orderOn)
        {
            bool handRowForCaster = false, handRowListed = false;
            ReadHandInterruptRows(bot, unit, castId, handRowForCaster, handRowListed);
            bool const planListed = plan && PlanInterruptListed(plan->interruptSpells, castId);
            listedCast = MustInterruptCast(handRowForCaster, handRowListed, planListed);
        }

        bool const claimed = bot->GetGroup() &&
            BuffClaimRegistry::IsClaimedByOther(bot->GetGUID(), unit->GetGUID(), InterruptClaimKey());
        // AiPlayerbot.DungeonRunCharmYield: a charmed group member's cast is never interrupted (Counterspell, Shield
        // Bash, Pummel on the ally are what killed four damage dealers in 109 s); a damage-break Possess ally counts
        // whichever way the key is set.
        bool const offLimits = AttackersValue::CharmedAllyForbidsHarmful(unit, bot);
        // The rotation's designated kicker owns every listed cast this tick:
        // another member keeps its ready kick for a cast nobody lists instead
        // of spending it on the way (or dropping it entirely).
        if (rotationHandled && listedCast)
            continue;
        int const tier = InterruptTargetTierFor(orderOn, priority, listedCast, claimed, offLimits);
        if (tier == kInterruptTargetRejected)
            continue;
        if (!best || tier < bestTier)
        {
            best = unit;
            bestTier = tier;
        }
        if (bestTier == 0)
            break; // a free priority cast cannot be beaten
    }

    // One interrupter per cast: claim the pick so the next interrupter that
    // recalculates (same tick or the next few seconds) skips this cast for
    // another one. Only written after the ready check above.
    // A shock that can still be vetoed must leave the cast available to the other interrupter.
    if (best && bot->GetGroup() && !(interruptSpell == "earth shock" && TortoiseBots::aoe::PlayerLedDungeon(bot) &&
        CastsAtParty(ai, best) && OtherPartyInterruptReady(bot, best)))
        BuffClaimRegistry::Claim(bot->GetGUID(), best->GetGUID(), InterruptClaimKey());

    if (measured && best)
        ai->NoteReactionKickPick(best);
    return best;
}
