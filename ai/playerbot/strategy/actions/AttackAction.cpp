
#include "playerbot/playerbot.h"
#include "host/TbGuidKey.h"
#include "host/TbHostFishing.h"
#include "host/TbPetHelpers.h"
#include "host/run/TbRunTuning.h"
#include "host/run/TbRunHooks.h"
#include "playerbot/policy/combat/MoveOutCollisionPolicy.h"
#include "TbBotMgr.h"
#include "AttackAction.h"
#include "host/TbWarlockRaid.h"
#include "FankrissFocusActions.h"
#include "MovementActions.h"
#include "PatchwerkSoakerActions.h"
#include "playerbot/FankrissGauntletPolicy.h"
#include "MovementGenerator.h"
#include "CreatureAI.h"
#include "playerbot/LootObjectStack.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/BotDiagnostics.h" // SC_LOG for attack-command diagnostic trace
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/strategy/triggers/GenericTriggers.h"
#include "playerbot/strategy/actions/GenericActions.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/strategy/values/DpsTargetValue.h"
#include "playerbot/policy/combat/StealthOpenerPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/policy/combat/RunnerFinishPolicy.h"
#include "GenericActions.h"
#include "../../../../runtime/AttackOrderPolicy.h"
#include "../../../../runtime/PetEngagePolicy.h"
#include "../../../../runtime/policy/pet/PetAttackTargetPolicy.h"

#include "playerbot/strategy/actions/BossTacticsActions.h"

#include <algorithm>
#include <map>
#include <utility>

using namespace ai;

namespace
{
void CommitExplicitAttackTarget(PlayerbotAI* ai, ObjectGuid guid)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    context->GetValue<ObjectGuid>("attack target")->Set(guid);
    context->GetValue<ObjectGuid>("explicit attack target")->Set(guid);
    // A command commit is a player's order until the run marks it as its own (Commander's NoteRunOrder, after the
    // action): the carrier override never takes a player's target away (OrderIsAutomated).
    context->GetValue<ObjectGuid>("automated attack target")->Set(ObjectGuid());

    // A player's order outranks an earlier reach give-up. That give-up puts the
    // creature and its whole kind on the "unreachable" lists for five minutes,
    // and AttackersValue::IgnoreTarget hides such a creature unless it hits this
    // bot. The ordered mob was then missing from the bot's own attacker list: no
    // "has attackers", no tank/dps assist, and the first time the order went
    // invalid (the mage's Frost Nova) nothing picked it up again. A tank stood
    // idle beside a fight for 55 s and engaged the next mob of that kind only
    // when the five minutes ran out. If the mob really is out of reach, the
    // reach action gives up on it again after 15 s.
    context->GetValue<std::map<ObjectGuid, uint32>&>("unreachable targets")->Get().erase(guid);
    // ... and the ledge rule's let-go of that target (AttackersValue::RunnerLetGoAtLedge).
    context->GetValue<std::map<ObjectGuid, RunnerLedgeEntry>&>("runners let go")->Get().erase(guid);
    // The order also lifts a creature aura keep-out set-aside: the bot holds
    // outside the ring on it (or, on the keep-out creature itself, fights it).
    context->GetValue<std::map<ObjectGuid, uint32>&>("keepout set aside")->Get().erase(guid);
    if (Unit* unit = ai->GetUnit(guid))
    {
        if (unit->IsCreature())
            context->GetValue<std::map<uint32, uint32>&>("unreachable entries")->Get().erase(unit->GetEntry());
    }

    // Target and attacker values may have been evaluated earlier in this same
    // second while the bot was following.  Invalidate them now so the first
    // combat decision sees the command target instead of clearing it as stale.
    context->GetValue<bool>("invalid target", "current target")->Reset();
    context->GetValue<std::list<ObjectGuid>>("attackers")->Reset();
    context->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
    context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Reset();
    context->GetValue<Unit*>("dps target")->Reset();
    context->GetValue<Unit*>("tank target")->Reset();
    context->GetValue<bool>("has attackers")->Reset();
}
}

bool AttackAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();

    Unit* target = GetTarget();
    if (target && target->IsInWorld() && target->GetMapId() == bot->GetMapId())
    {
        if (GroundFightHeld(ai, target) && !bot->IsWithinMeleeRange(target) &&
            (ai->IsTank(bot) || !ai->IsRanged(bot) || !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS)))
            return false;
        // Leave a crowd-controlled target to the CC and take the next one.
        // Player attack orders elsewhere call Attack() directly and keep the
        // explicit target. If this bot is already swinging at it, stop the
        // auto-attack and cast so the hold is not broken waiting for reselect.
        if (FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target) &&
            AI_VALUE(ObjectGuid, "explicit attack target") != target->GetGUID())
        {
            if (bot->GetVictim() == target)
            {
                bot->AttackStop();
                ai->InterruptSpell(true, "cc_target");
            }
            return false;
        }
        return Attack(requester, target);
    }

    return false;
}

bool AttackMyTargetAction::Execute(Event& event)
{
    Player* const owner = event.GetOwner();
    if (!owner && event.HasOwner())
        return false;
    Player* requester = owner ? owner : GetMaster();
    SC_LOG("attack-cmd entry bot=%s requester=%s eventOwner=%s",
           (bot ? bot->GetName() : "(null)").c_str(),
           (requester ? requester->GetName() : "(null)").c_str(),
           (owner ? owner->GetName() : "(null)").c_str());

    // A new explicit command supersedes any previous command-only priority.
    // Autonomous AttackAction callers do not touch this marker.
    context->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());

    if(requester)
    {
        const ObjectGuid guid = requester->GetTarget();
        SC_LOG("attack-cmd selection bot=%s requester=%s selGuid=0x%016llx",
               (bot ? bot->GetName() : "(null)").c_str(),
               (requester->GetName()).c_str(),
               (unsigned long long)tbhost::GuidKey(guid));

        if (!guid.IsEmpty())
        {
            Unit* tgt = ai->GetUnit(guid);
            // A whispered "attack" ends a stay like the .bot attack orders do
            // (those already ended it; a second call changes nothing).
            TortoiseBots::BotMgr& host = TortoiseBots::BotMgr::Instance();
            TortoiseBots::MovementOrder const told = host.MovementOrderOf(bot->GetGUID());
            auto const onHold = [&] { return told.Holds() && !ai->RunHoldActive() && ai->HasStrategy(told.word, BotState::BOT_STATE_NON_COMBAT); };
            bool const heldBefore = onHold();
            if (tgt)
                ai->EndStayForOrder();
            SC_LOG("attack-cmd target bot=%s tgt=%s tgtMap=%d botMap=%u",
                   (bot ? bot->GetName() : "(null)").c_str(),
                   (tgt ? tgt->GetName() : "(null-unit)").c_str(),
                   tgt ? (int)tgt->GetMapId() : -1,
                   bot ? bot->GetMapId() : 0);

            // An explicit order carries the walk to the target with it: the requester
            // already validated the target at order range, so the bot's own gate must
            // not refuse it for being beyond the background sight distance. The bot
            // still walks there through the combat reach chain after accepting.
            static float const orderDistance = sPlayerbotAIConfig.reactDistance;
            if (Attack(requester, tgt, orderDistance, true))
            {
                CommitExplicitAttackTarget(ai, guid);
                if (!host.IsBot(requester->GetGUID()))
                {
                    host.NoteMovementOrder(bot, "attack");
                    host.NotePlayerOrder(bot, "attack");
                }
                SC_LOG("attack-cmd OK bot=%s tgt=%s",
                       (bot ? bot->GetName() : "(null)").c_str(),
                       (tgt ? tgt->GetName() : "(null)").c_str());
                return true;
            }
            // Refused (a friendly unit, a dead one): what he was told before still holds.
            if (TortoiseBots::GoesBackToHold(false, heldBefore, onHold(), true))
                TortoiseBots::engine::HoldMovement(bot, told);
            SC_LOG("attack-cmd FAIL bot=%s — Attack() returned false", (bot ? bot->GetName() : "(null)").c_str());
        }
        else if (verbose)
        {
            SC_LOG("attack-cmd FAIL bot=%s — requester has no selection", (bot ? bot->GetName() : "(null)").c_str());
            ai->TellError(requester, "You have no target");
        }
    }
    else
    {
        SC_LOG("attack-cmd FAIL bot=%s — no requester (event has no owner, no master)", (bot ? bot->GetName() : "(null)").c_str());
    }

    return false;
}

bool AttackRTITargetAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    context->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());

    // A player's attack order (the addon / `.bot attack`, TbOrders AttackThroughMark) carries the
    // player's own target in the event. That unit IS the order: attack it directly. Read through the
    // mark instead, the order died whenever the bot itself did not see the unit yet - "rti target"
    // only accepts a marked unit inside SightDistance AND in the bot's line of sight - so behind a
    // corner, a doorway or a pillar every order answered "I dont see my rti attack target" (live
    // 2026-12-14, Shadowfang Keep: 27 of 27 attack orders to the priest, hunter and rogue refused).
    // The bot walks to the unit through the combat reach chain like after "attack my target".
    bool const runIssued = event.getSource() == "tb run order" || event.getSource() == "tb run focus";
    ObjectGuid const ordered = (event.getSource() == "tb order" || event.getSource() == "tb run order") ? event.getObject() : ObjectGuid();
    if (!ordered.IsEmpty())
    {
        Unit* unit = ai->GetUnit(ordered);
        if (unit && unit->IsInWorld() && unit->GetMapId() == bot->GetMapId() &&
            Attack(requester, unit, sPlayerbotAIConfig.reactDistance, true, runIssued))
        {
            CommitExplicitAttackTarget(ai, ordered);
            return true;
        }
        if (!unit || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId())
            ai->TellError(requester, "I can't reach that target");
        return false;
    }

    Unit* rtiTarget = AI_VALUE(Unit*, "rti target");
    if (rtiTarget && rtiTarget->IsInWorld() && rtiTarget->GetMapId() == bot->GetMapId())
    {
        // Same explicit-order ceiling as "attack my target": the mark is the player's
        // order and the bot walks there after accepting.
        if (Attack(requester, rtiTarget, sPlayerbotAIConfig.reactDistance, true, runIssued))
        {
            CommitExplicitAttackTarget(ai, rtiTarget->GetGUID());
            return true;
        }
    }
    else
    {
        ai->TellError(requester, "I dont see my rti attack target");
    }

    return false;
}

bool AttackMyTargetAction::isUseful()
{
    return true;
}

bool AttackRTITargetAction::isUseful()
{
    return true;
}

namespace
{
Unit* UsablePetAttackTarget(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    if (!ai || !bot || !unit || !unit->IsInWorld() || unit->GetMap()!=bot->GetMap() || !unit->IsAlive() ||
        unit==bot || !bot->IsValidAttackTarget(unit) || sServerFacade.IsFriendlyTo(bot,unit) ||
        !AttackersValue::IsValid(unit, bot, nullptr, false, false))
        return nullptr;
    return unit;
}

}

Unit* ai::PetAttackTarget(PlayerbotAI* ai)
{
    if (!ai) return nullptr;
    Player* bot=ai->GetBot();
    if (!bot || !bot->IsInWorld() || !bot->GetMap()) return nullptr;
    Player* master=ai->GetMaster();
    if (master==bot) master=nullptr;
    Player* tank=nullptr;
    if (Group* group=bot->GetGroup())
        for (Player* member: LiveGroupMembers(group))
        {
            if (!member || member==bot || !member->IsAlive() || member->GetMap()!=bot->GetMap()) continue;
            if (PlayerbotAI::IsTank(member)) { tank=member; break; }
        }
    Unit* current=UsablePetAttackTarget(ai,bot,ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get());
    Unit* masterVictim=master?UsablePetAttackTarget(ai,bot,master->GetVictim()):nullptr;
    Unit* masterSelected=master?UsablePetAttackTarget(ai,bot,ai->GetUnit(master->GetTarget())):nullptr;
    Unit* tankVictim=tank?UsablePetAttackTarget(ai,bot,tank->GetVictim()):nullptr;
    Unit* tankSelected=tank?UsablePetAttackTarget(ai,bot,ai->GetUnit(tank->GetTarget())):nullptr;
    TortoiseBots::pet::PetAttackTargetFacts facts;
    facts.currentTargetUsable=current!=nullptr;
    facts.masterVictimUsable=masterVictim!=nullptr;
    facts.masterSelectedUsable=masterSelected!=nullptr;
    facts.tankVictimUsable=tankVictim!=nullptr;
    facts.tankSelectedUsable=tankSelected!=nullptr;
    switch (TortoiseBots::pet::PickPetAttackTarget(facts))
    {
        case TortoiseBots::pet::PetAttackTargetPick::CurrentTarget: return current;
        case TortoiseBots::pet::PetAttackTargetPick::MasterVictim: return masterVictim;
        case TortoiseBots::pet::PetAttackTargetPick::MasterSelected: return masterSelected;
        case TortoiseBots::pet::PetAttackTargetPick::TankVictim: return tankVictim;
        case TortoiseBots::pet::PetAttackTargetPick::TankSelected: return tankSelected;
        case TortoiseBots::pet::PetAttackTargetPick::None: return nullptr;
    }
    return nullptr;
}

namespace
{
struct PetIdleStepNote
{
    std::uint32_t atMs = 0;
    bool wakes = false;
};

// TortoiseBots.Run.HoldClearOfIdle: whether the pet's walk to where the core lets it stop (touch behind the target, or its
// autocast spell's range with sight) enters a sleeping pack's waking range. The same target is judged at most once a second; the answer is kept in between.
bool PetAttackIdleStepWakes(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target)
{
    static thread_local std::map<std::pair<std::uint64_t, std::uint64_t>, PetIdleStepNote> notes;
    std::uint64_t const petKey = TortoiseBots::guid::Key(pet->GetGUID());
    std::uint64_t const targetKey = TortoiseBots::guid::Key(target->GetGUID());
    auto const key = std::make_pair(petKey, targetKey);
    std::uint32_t const now = WorldTimer::getMSTime();
    float const chaseYd = pet->GetPetChaseDistance();
    float const stopYd = ai::PetAttackStopYd(sPlayerbotAIConfig.meleeDistance, pet->GetCombatReach(),
        target->GetCombatReach(), chaseYd, chaseYd > 0.0f && pet->IsWithinLOSInMap(target));
    ai::StandPullWalkPoint const at{pet->GetPositionX(), pet->GetPositionY(), pet->GetPositionZ()};
    ai::StandPullWalkPoint const hit = ai::PetAttackStopPoint(at,
        ai::StandPullWalkPoint{target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()},
        target->GetOrientation(), stopYd, chaseYd <= 0.0f && target->GetVictim() != pet);
    bool wakes = false;
    if (ai::MoveOutCollisionWalkNeeded(at, hit))
    {
        auto const it = notes.find(key);
        if (it != notes.end() && now - it->second.atMs < 1000)
            return it->second.wakes;
        std::vector<ai::StandPullIdlePack> packs;
        ai::CollisionIdlePacksRead(ai, bot, packs);
        packs.erase(std::remove_if(packs.begin(), packs.end(),
            [&](ai::StandPullIdlePack const& pack) { return pack.id == targetKey; }), packs.end());
        WorldPosition const from(pet);
        WorldPosition const to(pet->GetMapId(), hit.x, hit.y, hit.z);
        wakes = ai::WalkWakesIdlePack(bot, from, to, packs);
    }
    if (notes.size() > 4096)
        notes.clear();
    notes[key] = PetIdleStepNote{now, wakes};
    return wakes;
}
}

namespace
{
char const* const kPetIdleHeldLog = "pet held passive";
char const* const kPetIdleTimeoutLog = "pet released after 20 s";
}

bool ai::PetIdleHoldApply(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target, PetIdleHoldEvent event,
    bool petAlreadyOnTarget, bool newTargetAllowed, bool playerOrdered)
{
    if (!ai || !bot)
        return false;
    PetIdleHoldFacts f;
    f.keyOn = ai::ClearOfIdleStepsOn(bot);
    f.playerOrdered = playerOrdered || (pet && ai->PlayerPetOrdered(pet->GetGUID())) ||
        (target && ai::StandPullPlayerOrdered(ai, target));
    f.petAlreadyOnTarget = petAlreadyOnTarget;
    f.newTargetAllowed = newTargetAllowed;
    f.targetKey = target ? TortoiseBots::guid::Key(target->GetGUID()) : 0;
    f.nowMs = WorldTimer::getMSTime();
    PetIdleHoldResult const r = ai::PetIdleHoldStep(ai->IdlePetHold(), event, f);
    if (r.decision == PetIdleHoldDecision::Park)
    {
        ai->NoteIdlePetHoldTarget(target ? target->GetGUID() : ObjectGuid());
        ai->ParkPetForIdleHold();
        if (pet && bot->GetSession())
        {
            uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(COMMAND_FOLLOW);
            tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());
        }
        sLog.outString("TortoiseBots: hold-clear-of-idle: %s %s", bot->GetName().c_str(), kPetIdleHeldLog);
    }
    else if (r.decision == PetIdleHoldDecision::Keep)
    {
        if (event == PetIdleHoldEvent::Refused)
        {
            ai->NoteIdlePetHoldTarget(target ? target->GetGUID() : ObjectGuid());
            if (pet && pet->GetReactState() != REACT_PASSIVE)
            {
                ai->ParkPetForIdleHold();
                if (bot->GetSession())
                {
                    uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(COMMAND_FOLLOW);
                    tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());
                }
            }
        }
    }
    else if (r.decision == PetIdleHoldDecision::Release)
    {
        ai->NoteIdlePetHoldTarget(ObjectGuid());
        if (r.restoreStance)
            ai->ReleaseIdlePetHoldStance();
        else
            ai->YieldIdlePetHold();
        if (r.why == PetIdleHoldWhy::Timeout)
            sLog.outString("TortoiseBots: hold-clear-of-idle: %s %s", bot->GetName().c_str(), kPetIdleTimeoutLog);
    }
    return r.refuse;
}

bool ai::PetIdleHoldOrderRefused(PlayerbotAI* ai, Player* bot, Pet* pet, Unit* target)
{
    if (!ai || !bot || !pet || !target)
        return false;
    if (ai->PlayerPetOrdered(pet->GetGUID()) || ai::StandPullPlayerOrdered(ai, target))
    {
        if (ai->IsIdlePetHoldParked())
            ai::PetIdleHoldApply(ai, bot, pet, target, PetIdleHoldEvent::PlayerOrder, false, false, true);
        return false;
    }
    bool const wakes = PetAttackIdleStepWakes(ai, bot, pet, target);
    if (wakes)
    {
        bool const alreadyOnTarget = pet->GetVictim() != nullptr && pet->GetVictim() != target;
        return ai::PetIdleHoldApply(ai, bot, pet, target, PetIdleHoldEvent::Refused, alreadyOnTarget, false, false);
    }
    if (ai->IsIdlePetHoldParked())
        ai::PetIdleHoldApply(ai, bot, pet, target, PetIdleHoldEvent::Allowed, false, false, false);
    return false;
}

void ai::PetIdleHoldOnHarmfulCast(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!ai || !bot || !target || !target->IsAlive() || !target->IsInWorld())
        return;
    if (!ai::ClearOfIdleStepsOn(bot))
    {
        if (ai->IsIdlePetHoldParked())
            ai::PetIdleHoldApply(ai, bot, nullptr, nullptr, PetIdleHoldEvent::KeyOff, false, false, false);
        return;
    }
    Pet* pet = bot->GetPet();
    if (!pet || !pet->IsAlive() || !pet->IsInWorld())
        return;
    // A pet already on a target when the refusal starts is left alone.
    if (pet->GetVictim())
        return;
    if (!bot->IsValidAttackTarget(target))
        return;
    if (ai->PlayerPetOrdered(pet->GetGUID()) || ai::StandPullPlayerOrdered(ai, target))
    {
        if (ai->IsIdlePetHoldParked())
            ai::PetIdleHoldApply(ai, bot, pet, target, PetIdleHoldEvent::PlayerOrder, false, false, true);
        return;
    }
    bool const wakes = PetAttackIdleStepWakes(ai, bot, pet, target);
    ai::PetIdleHoldApply(ai, bot, pet, target,
        wakes ? PetIdleHoldEvent::Refused : PetIdleHoldEvent::Allowed, false, false, false);
}

void ai::PetIdleHoldSupervise(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || !bot->IsInWorld())
        return;
    Pet* pet = bot->GetPet();
    Unit* const petVictim = pet && pet->IsAlive() && pet->IsInWorld() ? pet->GetVictim() : nullptr;
    bool const petVictimLive = petVictim && petVictim->IsAlive() && petVictim->IsInWorld();
    ObjectGuid const victimGuid = petVictimLive ? petVictim->GetGUID() : ObjectGuid();
    ObjectGuid const seenVictim = ai->IdlePetHoldSeenVictim();
    ai->NoteIdlePetHoldSeenVictim(victimGuid);
    PetIdleHoldState& st = ai->IdlePetHold();
    if (!ai->IsIdlePetHoldParked())
    {
        if (st.expiredTarget != 0 && (!ai::ClearOfIdleStepsOn(bot) || !bot->IsInCombat()))
            ai::PetIdleHoldApply(ai, bot, pet, nullptr,
                ai::ClearOfIdleStepsOn(bot) ? PetIdleHoldEvent::FightOver : PetIdleHoldEvent::KeyOff, false, false, false);
        if (ai::ClearOfIdleStepsOn(bot) && bot->IsAlive() && pet && pet->IsAlive() && pet->IsInWorld())
        {
            // The core's own melee send (Unit::Attack -> OwnerAttacked): hold before the engine arms the attack this tick.
            if (bot->IsInCombat() && !petVictim && pet->GetReactState() != REACT_PASSIVE &&
                !ai->PlayerPetOrdered(pet->GetGUID()))
            {
                Unit* target = bot->GetVictim();
                if (!target || !target->IsAlive() || !target->IsInWorld())
                    target = ai->GetAiObjectContext()
                        ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
                if (target && target->IsAlive() && target->IsInWorld() && bot->IsValidAttackTarget(target) &&
                    !ai::StandPullPlayerOrdered(ai, target) &&
                    st.expiredTarget != TortoiseBots::guid::Key(target->GetGUID()) &&
                    PetAttackIdleStepWakes(ai, bot, pet, target))
                    ai::PetIdleHoldApply(ai, bot, pet, target, PetIdleHoldEvent::Refused, false, false, false);
            }
            // A pet the core sent on its own (after a kill, on damage, on a melee start): stop it while its remaining walk
            // still wakes a pack. A pet already on its target before this tick is left alone.
            if (petVictimLive && victimGuid != seenVictim && !ai->PlayerPetOrdered(pet->GetGUID()) &&
                !ai::StandPullPlayerOrdered(ai, petVictim) && bot->IsValidAttackTarget(petVictim) &&
                st.expiredTarget != TortoiseBots::guid::Key(victimGuid) &&
                PetAttackIdleStepWakes(ai, bot, pet, petVictim))
                ai::PetIdleHoldApply(ai, bot, pet, petVictim, PetIdleHoldEvent::Refused, false, false, false);
        }
        return;
    }
    if (!ai::ClearOfIdleStepsOn(bot))
    {
        PetIdleHoldEvent const ev = TortoiseBots::run::tuning::HoldClearOfIdleOn()
            ? PetIdleHoldEvent::RunEnd : PetIdleHoldEvent::KeyOff;
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, ev, false, false, false);
        return;
    }
    if (!bot->IsAlive())
    {
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, PetIdleHoldEvent::Death, false, false, false);
        return;
    }
    if (!pet || !pet->IsAlive() || !pet->IsInWorld() || pet->GetGUID() != ai->IdlePetHoldPetGuid())
    {
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, PetIdleHoldEvent::Dismiss, false, false, false);
        return;
    }
    if (ai->PlayerPetOrdered(pet->GetGUID()))
    {
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, PetIdleHoldEvent::PlayerOrder, false, false, true);
        return;
    }
    if (!bot->IsInCombat())
    {
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, PetIdleHoldEvent::FightOver, false, false, false);
        return;
    }
    if (st.held && WorldTimer::getMSTime() - st.heldAtMs >= kPetIdleHoldMs)
    {
        ai::PetIdleHoldApply(ai, bot, pet, nullptr, PetIdleHoldEvent::Tick, false, false, false);
        return;
    }
    ObjectGuid const heldGuid = ai->IdlePetHoldTarget();
    Unit* heldTarget = heldGuid.IsEmpty() ? nullptr : ai->GetUnit(heldGuid);
    if (!heldGuid.IsEmpty() && (!heldTarget || !heldTarget->IsAlive() || !heldTarget->IsInWorld()))
    {
        bool newAllowed = false;
        Unit* cur = ai->GetAiObjectContext()
            ? ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() : nullptr;
        if (cur && cur->IsAlive() && cur->IsInWorld() && cur->GetGUID() != heldGuid &&
            bot->IsValidAttackTarget(cur) && !ai->PlayerPetOrdered(pet->GetGUID()) &&
            !ai::StandPullPlayerOrdered(ai, cur) && !PetAttackIdleStepWakes(ai, bot, pet, cur))
            newAllowed = true;
        ai::PetIdleHoldApply(ai, bot, pet, cur ? cur : heldTarget, PetIdleHoldEvent::TargetDead, false,
            newAllowed, false);
    }
}

bool AttackAction::CanPetAttack(PlayerbotAI* ai, Pet* pet, Unit* target)
{
    if (!ai || !pet || !pet->IsAlive())
        return false;

    if (!target || !target->IsAlive())
        return false;

    Player* bot = ai->GetBot();
    if (!bot || !bot->IsValidAttackTarget(target))
        return false;

    if (!AttackersValue::IsValid(target, bot, nullptr, false, false))
        return false;

    // A needs_aura entry (a Shade of Jin'do) takes damage only from a carrier's own direct hit: a pet's damage is
    // credited to the pet and the core zeroes it, so the order would only park the pet off the boss.
    if (AuraGatedDirectOnlyDamage(sPlayerbotAIConfig.dungeonRunAuraGatedTargets,
            GetBossTactics().RequiredAura(bot->GetMapId(), target->GetEntry())))
        return false;

    // AiPlayerbot.DungeonRunCharmYield: the pet never takes the raid's charmed member either; the owner's own attack
    // is refused on the same rule. A damage-break charm (Possess 17244) is still no pet target, key on or off.
    if (AttackersValue::CharmedAllyForbidsHarmful(target, bot))
        return false;

    // dmn-r10: under a stand pull's leash the pet stays at its owner in the window and goes only for a unit within the chase edge of the
    // stand after it (the hunter's pet at Maraudon orange step 286 ran into the pack and became the healer's first out-of-range patient).
    if (StandLeashPetHeld(ai, bot, target))
        return false;

    // TortoiseBots.Run.RunnerGuard: no pet follows a runner into an idle pack.
    if (ai::RunnerGuardBeside(ai, bot, target))
        return false;

    // #1265 ledge hold v3: on a ledge row the pet is not sent at a unit beyond the line, so no AttackStart goes out for it (its chase
    // would cross before any later check). The key off or a row without a line: nothing changes.
    if (ai::LedgeHoldBeyondFor(ai, bot, target, "pet"))
        return false;

    // Don't send the pet to attack if waiting for attack
    if (WaitForAttackStrategy::ShouldWait(ai) || GuideHoldsTarget(ai))
        return false;

    // An ordered pull holds the pet even when the wait clock does not run
    // yet (pre-combat) or was just restamped: the party is still parked at
    // the anchor until the join window elapses.
    if (ai->HasPullWindow())
        return false;

    // The "wait for attack" clock above only runs with a real player
    // master. A party run by bots alone has none, so with a live tank in
    // the group the pet waits out the tank's lead window (~2 s from the
    // group's combat start) first; solo pets and tankless groups are the
    // fallback holders and keep engaging at once (runtime/PetEngagePolicy.h).
    if (bot->GetGroup())
    {
        TortoiseBots::PetEngageInputs engage;
        engage.grouped = true;
        engage.tankInGroup = !ai::IsPetTauntAllowed(ai, bot);
        engage.playerMaster = ai->HasRealPlayerMaster();
        {
            Player* targetPlayer = dynamic_cast<Player*>(target);
            engage.enemyPlayer = targetPlayer && !sServerFacade.IsFriendlyTo(bot, target);
        }
        time_t const combatStart = ai->GetAiObjectContext()->GetValue<time_t>("combat start time")->Get();
        engage.inCombat = combatStart > 0;
        engage.combatElapsedSeconds = combatStart > 0 ? static_cast<uint32_t>(time(0) - combatStart) : 0;
        bool const raidDemonReady = WarlockEndgameDps(ai, target, true) && TargetFightsGroup(bot, target);
        if (!raidDemonReady && TortoiseBots::ShouldHoldPetForTankLead(engage))
            return false;
    }

    if (ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT) &&
        bot->GetDistance(target) >= ai->GetRange("spell"))
        return false;

    // TortoiseBots.Run.RestChaseClear: at rest or gather, a pet is not sent where its attack chase ends inside a seen
    // sleeping pack's range (the same helper as the bot reach, rest rule only; a player's own pet order is exempt).
    if (pet->GetVictim() != target && !ai->PlayerPetOrdered(pet->GetGUID()) &&
        ai::IdleClearReachHeld(ai, bot, target, sPlayerbotAIConfig.meleeDistance, true))
        return false;

    // TortoiseBots.Run.HoldClearOfIdle: a pet not already on this target is not sent where its walk to the hit spot wakes an
    // idle pack; while refused it is held passive and called to follow (a player's own order is exempt). The pet is left
    // alone when it already has a target; the hold is let go when this order is allowed or its 20 s ran out.
    if (ai::ClearOfIdleStepsOn(bot) && pet->GetVictim() != target && !ai::StandPullPlayerOrdered(ai, target) &&
        !ai->PlayerPetOrdered(pet->GetGUID()) &&
        (ai->IsIdlePetHoldParked() || PetAttackIdleStepWakes(ai, bot, pet, target)))
    {
        // Last of the refusals, so that a hold is never let go for an order that another rule then stops.
        // A held pet is asked here too: an order whose walk is clear ends the hold, so the passive check below lets it go.
        bool const refused = PetIdleHoldOrderRefused(ai, bot, pet, target);
        if (refused)
        {
            if (!ai->IsIdlePetHoldParked())
                ai::IdleStepRefusedLog(bot, "pet attack");
            return false;
        }
    }

    // Don't send the pet to attack if set to passive
    if (pet->GetReactState() == REACT_PASSIVE && !ai->CanDirectHeldGuardPet(pet->GetGUID()))
        return false;

    // Keep pet off CC'd targets unless RTI mark says to ignore it, plus damage immunity gate
    bool ccProtected = !PossibleAttackTargetsValue::HasIgnoreCCRti(target, bot) &&
        (PossibleAttackTargetsValue::HasBreakableCC(target, bot) ||
         PossibleAttackTargetsValue::HasUnBreakableCC(target, bot));
    if (ccProtected || PossibleAttackTargetsValue::IsImmuneToDamage(target, bot))
        return false;

    return true;
}

bool AttackAction::ArmsMeleeSwing()
{
    // Every bot but a grouped healer arms the swing, ranged ones too (see
    // Attack()). A healer with no group is solo and may swing
    // (HealerMayArmMeleeSwing, runtime/AttackOrderPolicy.h): its heal rows have
    // nobody to heal and a refused damage cast leaves it no other way to damage
    // the mob.
    return TortoiseBots::HealerMayArmMeleeSwing(ai->IsHeal(bot), bot->GetGroup() != nullptr);
}

bool AttackAction::Attack(Player* requester, Unit* target, float maxDistance, bool acceptCurrentVictim, bool runIssued)
{
    // An opted-in Fankriss DPS attacks only its encounter pick (a healer's bug,
    // the shared Spawn, or the boss) while the fight runs.
    if (!FankrissDpsMayAttack(ai, target))
        return false;
    // Patchwerk: DPS hold their attack through the opening and the damage budget.
    if (target && target->GetEntry() == 16028 && PatchwerkDpsOpeningHold(ai))
        return false;
    if (!bot->IsAlive())
    {
        // A dead bot refuses every order silently otherwise: nothing below names
        // the bot's own death (only the target's), so the player re-sends a corpse.
        SC_LOG("attack-cmd FAIL bot=%s — bot is dead", (bot ? bot->GetName() : "(null)").c_str());
        if (verbose)
        {
            ai->TellPlayerNoFacing(requester, "I am dead");
        }

        return false;
    }

    MotionMaster &mm = *bot->GetMotionMaster();
	if (mm.GetCurrentMovementGeneratorType() == FLIGHT_MOTION_TYPE || (bot->IsFlying() && WorldPosition(bot).currentHeight() > 10.0f))
    {
        SC_LOG("attack-cmd FAIL bot=%s — taxi/flying", (bot ? bot->GetName() : "(null)").c_str());
        if (verbose)
        {
            ai->TellPlayerNoFacing(requester, "I cannot attack in flight");
        }

        return false;
    }

    if (IsTargetValid(requester, target, maxDistance))
    {
        if (acceptCurrentVictim && tbhost::fishing::StopForCombat(ai))
            ai->ClearActionClock();
        SC_LOG("attack-cmd valid-tgt bot=%s tgt=%s mounted=%d range=%.1f",
               (bot ? bot->GetName() : "(null)").c_str(),
               (target ? target->GetName() : "(null)").c_str(),
               bot ? (int)bot->IsMounted() : -1,
               target ? sServerFacade.GetDistance2d(bot, target) : -1.0f);
        if (bot->IsMounted() && (sServerFacade.GetDistance2d(bot, target) < 40.0f || bot->IsFlying()))
        {
            ai->Unmount();

            if (bot->IsFlying())
            {
                return true;
            }
        }

        ObjectGuid guid = target->GetGUID();
        bot->SetSelection(target->GetGUID());

        Unit* oldTarget = AI_VALUE(Unit*, "current target");
        if(oldTarget)
        {
            SET_AI_VALUE(Unit*, "old target", oldTarget);
        }

        SET_AI_VALUE(Unit*, "current target", target);
        AI_VALUE(LootObjectStack*, "available loot")->Add(guid);

        Pet* pet = bot->GetPet();
        if (pet)
        {
            // A charm hold owns the stance while a creature-charmed group member is up.
            if (pet->GetReactState() == REACT_PASSIVE && !ai->GetMaster() && !ai->IsCharmPetHoldActive() && !ai->IsStandLeashPetParked())
            {
                pet->SetReactState(REACT_DEFENSIVE);
            }

            // A pet parked by the bystander guard is passive: it ignores AttackStart and takes its owner's order.
            bool const byOrder = bot->GetSession() && ai->CanDirectHeldGuardPet(pet->GetGUID()) &&
                pet->GetVictim() != target;
            UnitAI* creatureAI = ((Creature*)pet)->AI();
            if (creatureAI && CanPetAttack(ai, pet, target))
            {
                creatureAI->AttackStart(target);
                if (byOrder)
                {
                    uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(COMMAND_ATTACK);
                    tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, target->GetGUID());
                }
            }
        }

        const bool isWaitingForAttack = WaitForAttackStrategy::ShouldWait(ai) || GuideHoldsTarget(ai);

        // A feral cat opens from stealth: do not arm the swing while its prowl
        // is still to come, or the first swing breaks the stealth before the
        // Pounce/Ravage rows get a tick. The idle "melee" action re-arms the
        // swing once the opener has spent the aura.
        const bool stealthedStrategy = ai->HasStrategy("stealthed", BotState::BOT_STATE_COMBAT);
        const bool rogueInStealth = bot->GetClass() == CLASS_ROGUE && ai->HasAura("stealth", bot);
        StealthOpenerFacts openerFacts;
        if (bot->GetClass() == CLASS_DRUID)
        {
            openerFacts.hasStealthKit = stealthedStrategy ||
                ai->HasStrategy("stealth dps feral pve", BotState::BOT_STATE_COMBAT);
            if (openerFacts.hasStealthKit)
            {
                openerFacts.knowsOpener = KnowsStealthOpener(StealthOpenerClass::Druid,
                    [this](char const* spell) { return ai->HasSpell(spell); });
                openerFacts.hasProwlSpell = ai->HasSpell("prowl");
                openerFacts.spellReady = sServerFacade.IsSpellReady(bot, 5215);
                openerFacts.hasAura = ai->HasAura("prowl", bot) || stealthedStrategy;
                openerFacts.inCombat = StealthOpenerInCombat(sServerFacade.IsInCombat(bot), ai->IsGroupMemberNearInCombat());
                openerFacts.hasFightTarget = target != nullptr;
                openerFacts.timeoutMs = kCatStealthHoldTimeoutMs;
                openerFacts.inReach = target && bot->IsWithinMeleeRange(target);
                // The same WSG-flag refusal CastProwlAction applies: holding the swing for a prowl the
                // action will not cast would leave a flag carrier unable to defend itself.
                openerFacts.prowlBlocked = ai->HasAura(23333, bot) || ai->HasAura(23335, bot);
            }
        }
        else if (bot->GetClass() == CLASS_ROGUE)
        {
            openerFacts.hasStealthKit = rogueInStealth || stealthedStrategy ||
                ai->HasStrategy("stealth", BotState::BOT_STATE_COMBAT);
            if (openerFacts.hasStealthKit)
            {
                openerFacts.knowsOpener = KnowsStealthOpener(StealthOpenerClass::Rogue,
                    [this](char const* spell) { return ai->HasSpell(spell); });
                openerFacts.hasProwlSpell = ai->HasSpell("stealth");
                openerFacts.spellReady = sServerFacade.IsSpellReady(bot, 1784);
                openerFacts.hasAura = rogueInStealth || stealthedStrategy;
                openerFacts.inCombat = StealthOpenerInCombat(sServerFacade.IsInCombat(bot), ai->IsGroupMemberNearInCombat());
                openerFacts.hasFightTarget = target != nullptr;
                openerFacts.prowlBlocked = ai->HasAura(23333, bot) || ai->HasAura(23335, bot);
            }
        }

        const uint32_t nowMs = WorldTimer::getMSTime();
        if (!target)
        {
            stealthHoldTarget.Clear();
            stealthHoldSinceMs = 0;
        }
        else if (stealthHoldTarget != target->GetGUID())
        {
            stealthHoldTarget = target->GetGUID();
            stealthHoldSinceMs = 0;
        }

        const bool holdWanted = StealthHoldWanted(openerFacts);
        if (!holdWanted)
        {
            stealthHoldSinceMs = 0;
            stealthHoldTarget.Clear();
        }
        else if (openerFacts.inReach && !stealthHoldSinceMs)
        {
            stealthHoldSinceMs = nowMs ? nowMs : 1;
        }
        openerFacts.holdElapsedMs = stealthHoldSinceMs ? nowMs - stealthHoldSinceMs : 0;
        if (ai->OrderedRogueOpenerExpired(guid))
            openerFacts.holdElapsedMs = kStealthHoldTimeoutMs;

        const bool stealthOpenerPending = HoldsSwingForStealth(openerFacts);
        const bool stealthHoldActive = KeepsStealthHold(openerFacts);
        if ((stealthedStrategy || rogueInStealth) && !stealthHoldActive)
        {
            // No known opener, or the hold timed out: leave stealth and let the
            // normal rotation and swing take over.
            ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_COMBAT);
            ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_NON_COMBAT);
            if (bot->GetClass() == CLASS_DRUID && ai->HasAura("prowl", bot))
                ai->RemoveAura("prowl");
            else if (bot->GetClass() == CLASS_ROGUE && ai->HasAura("stealth", bot))
                ai->RemoveAura("stealth");
        }

        if (ai->CanMove(true) && !sServerFacade.isInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT))
        {
            sServerFacade.SetFacingTo(bot, target);
        }

        bool result = true;

        // Don't attack target if it is waiting for attack, in stealth, or
        // still has its stealth opener to land.
        if (!stealthHoldActive && !isWaitingForAttack && !stealthOpenerPending)
        {
            ai->PlayAttackEmote(1);
            // The second argument arms the auto-attack state (UNIT_STATE_MELEE_ATTACKING),
            // and in this core that state *is* the auto-attack: Player::Update only swings
            // while it is set. A "ranged" bot left unarmed did no damage at all once the
            // mob reached it: a bow cannot fire inside its minimum range and nothing else
            // swings, so hunters, and casters out of mana or between casts, stood and died
            // with the mob untouched (live 2026-12-05: a hunter 26 s at 0 yd, mob at 100 %).
            // The armed swing costs a caster nothing: the core holds it while a spell is
            // cast, and out of melee reach it simply does not land. Grouped healers keep
            // the deliberate hands-off handling.
            const bool meleeEval = ArmsMeleeSwing();
            // Unit::Attack returns false for the victim the bot is already
            // attacking (unless it only has to arm the melee swing). For an
            // explicit order that is the goal already reached, not a failure.
            // Automatic callers keep the raw result: a success ends the engine
            // tick, and some (razorgore engage) rely on the false as a guard.
            const bool alreadyAttacking = acceptCurrentVictim && TortoiseBots::IsAlreadyAttackingTarget(
                bot->GetVictim() == target, meleeEval, bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING));
            result = alreadyAttacking || bot->Attack(target, meleeEval);
            if (!result && bot->GetVictim() == target)
            {
                // A repeated order on the target the bot is already attacking: the
                // core reports no state change (Unit::Attack returns false when
                // m_attacking is already the victim), but the order is in effect,
                // so it succeeds. Without this every re-issued ".bot attack" on a
                // held target (a stunned boss that takes seconds to engage, a
                // re-send 3 s later) answers "could not execute attack".
                result = true;
            }
            SC_LOG("attack-cmd bot->Attack bot=%s tgt=%s result=%d meleeEval=%d",
                   (bot ? bot->GetName() : "(null)").c_str(),
                   (target ? target->GetName() : "(null)").c_str(),
                   (int)result,
                   (int)meleeEval);
        }
        else
        {
            SC_LOG("attack-cmd skip bot->Attack bot=%s — stealthed=%d isWaitingForAttack=%d openerPending=%d",
                   (bot ? bot->GetName() : "(null)").c_str(),
                   (int)ai->HasStrategy("stealthed", BotState::BOT_STATE_COMBAT),
                   (int)isWaitingForAttack,
                   (int)stealthOpenerPending);
        }

        if (result)
        {
            if (acceptCurrentVictim && bot->GetClass() == CLASS_ROGUE && stealthHoldActive)
            {
                ai->BeginOrderedRogueOpener(guid);
                if (rogueInStealth && !stealthedStrategy)
                {
                    ai->ChangeStrategy("+stealthed", BotState::BOT_STATE_COMBAT);
                    ai->ChangeStrategy("+stealthed", BotState::BOT_STATE_NON_COMBAT);
                }
            }
            // Force change combat state to have a faster reaction time
            ai->OnCombatStarted();
        }

        // The order carries the walk to the target with it (same as the grind and
        // enemy-player orders): accept alone leaves a bot standing 20-150 yd from a
        // mob it just ordered, because the combat reach only runs once the target is
        // already close. Only for an explicit maxDistance order; background callers
        // keep the old behaviour. The reach gives up on an unreachable target after
        // 15 s and blacklists it, so a bad order does not stick forever.
        if (result && maxDistance > 0.0f)
        {
            // The initial reach runs before the caller's CommitExplicitAttackTarget: carry the order's identity into it
            // so a player's or GM's explicit order is not held by automation (the stand-pull leash, the ledge hold),
            // while a run-issued order keeps its automated mark.
            ObjectGuid const previousExplicit = context->GetValue<ObjectGuid>("explicit attack target")->Get();
            ObjectGuid const previousAutomated = context->GetValue<ObjectGuid>("automated attack target")->Get();
            context->GetValue<ObjectGuid>("automated attack target")->Set(runIssued ? target->GetGUID() : ObjectGuid());
            context->GetValue<ObjectGuid>("explicit attack target")->Set(target->GetGUID());
            const bool rangedKit = ai->HasStrategy("ranged", BotState::BOT_STATE_COMBAT) &&
                !ai->HasStrategy("close", BotState::BOT_STATE_COMBAT);
            ai::Event reachEvent("attack my target", "", requester);
            ai->DoSpecificAction(rangedKit ? "reach spell" : "reach melee", reachEvent, true);
            context->GetValue<ObjectGuid>("automated attack target")->Set(previousAutomated);
            context->GetValue<ObjectGuid>("explicit attack target")->Set(previousExplicit);
        }

        return result;
    }

    SC_LOG("attack-cmd FAIL bot=%s — IsTargetValid rejected", (bot ? bot->GetName() : "(null)").c_str());
    return false;
}

bool AttackAction::IsTargetValid(Player* requester, Unit* target, float maxDistance)
{
    if (PossibleTriggersValue::IsHazardOnly(target) || TortoiseBots::run::AvoidHeldTarget(bot, target))
        return false;
    if (!target)
    {
        if (verbose)
        {
            ai->TellPlayerNoFacing(requester, "I have no target");
        }

        return false;
    }
    else if (sServerFacade.IsFriendlyTo(bot, target))
    {
        if (verbose)
        {
            std::ostringstream msg;
            msg << target->GetName();
            msg << " is friendly to me";
            ai->TellPlayerNoFacing(requester, msg.str());
        }

        return false;
    }
    else if (AttackersValue::CharmedAllyOffLimits(target, bot))
    {
        // AiPlayerbot.DungeonRunCharmYield: a creature's charm makes a group member hostile for ten seconds; the
        // raid still never attacks it, whatever ordered the pick.
        if (verbose)
        {
            std::ostringstream msg;
            msg << target->GetName();
            msg << " is a charmed group member";
            ai->TellPlayerNoFacing(requester, msg.str());
        }

        return false;
    }
    else if (IgnoreFankrissGauntlet(bot, target))
    {
        if (verbose)
            ai->TellPlayerNoFacing(requester, "Ignore gauntlet bugs while Fankriss is engaged");
        return false;
    }
    else if (sServerFacade.UnitIsDead(target))
    {
        if (verbose)
        {
            std::ostringstream msg;
            msg << target->GetName();
            msg << " is dead";
            ai->TellPlayerNoFacing(requester, msg.str());
        }

        return false;
    }
    else if (target->IsCreature() && static_cast<Creature*>(target)->IsInEvadeMode())
    {
        // The core refuses to start an attack on an evading creature (Unit::Attack) and
        // drops every point of damage aimed at it, so an order to attack one must not
        // even arm the auto-attack. The target values are already evade-aware, but they
        // are cached: a creature that entered evade after the target was picked still
        // reached this point through AttackAnythingAction, which then left the bot
        // hunting a mob it could never damage - and left "current target"/"attack target"
        // pointing at it, because a failed Attack() never replaces them.
        if (verbose)
        {
            std::ostringstream msg;
            msg << target->GetName();
            msg << " is evading";
            ai->TellPlayerNoFacing(requester, msg.str());
        }

        return false;
    }
    // Background targeting uses the sight distance; an explicit order passes its own
    // wider ceiling (the requester's order range) because the bot walks to the target
    // through the combat reach chain after accepting. The refusal still names the
    // limit so a genuinely out-of-reach order tells the player how far is too far.
    else if (sServerFacade.GetDistance2d(bot, target) > (maxDistance > 0.0f ? maxDistance : sPlayerbotAIConfig.sightDistance))
    {
        if (verbose)
        {
            std::ostringstream msg;
            msg << target->GetName();
            msg << " is too far away";
            ai->TellPlayerNoFacing(requester, msg.str());
        }

        return false;
    }

    // A needs_aura entry (BossTacticsPolicy.h) takes no damage from a bot without the row's aura: an explicit order
    // must not arm the auto-attack either (the target values are gated, a command is not). Its own refusal, after the
    // distance check: the gate answers "can I hurt it", not "can I reach it".
    if (sPlayerbotAIConfig.dungeonRunAuraGatedTargets && target->IsCreature())
    {
        std::uint32_t const requiredAura = GetBossTactics().RequiredAura(bot->GetMapId(), target->GetEntry());
        if (AuraGateRefuses(true, requiredAura, requiredAura != 0 && bot->HasAura(requiredAura)))
        {
            if (verbose)
            {
                std::ostringstream msg;
                msg << target->GetName();
                msg << " is immune to my damage without its aura";
                ai->TellPlayerNoFacing(requester, msg.str());
            }

            return false;
        }
    }

    return true;
}

bool AttackDuelOpponentAction::isUseful()
{
    return AI_VALUE(Unit*, "duel target");
}

bool AttackDuelOpponentAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    return Attack(requester, AI_VALUE(Unit*, "duel target"));
}
