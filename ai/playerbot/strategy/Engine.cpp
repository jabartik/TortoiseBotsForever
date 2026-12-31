
#include "playerbot/playerbot.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include <stdarg.h>
#include <cstring>
#include <iomanip>
#include <string_view>
#include <utility>

#include "Engine.h"
#include "shaman/ShamanTotemCommandPolicy.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/combat/SpellSchoolChoicePolicy.h"
#include "playerbot/policy/combat/AreaSpellSafetyPolicy.h"
// #include "playerbot/PerformanceMonitor.h" // E2E green
#include "playerbot/BotActionLog.h"
#include "host/TbPerfGuard.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunPlan.h"
#include "runtime/policy/OrderGuardPolicy.h"
#include "playerbot/strategy/values/DpsTargetValue.h"
#include "playerbot/strategy/values/AoeValues.h"
#include "playerbot/ForceRebuffPolicy.h"
#include "../../../runtime/ObservabilityEmitter.h"
#include "../../../runtime/WhyTrace.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SpellMgr.h"

namespace
{
    // Queueing decides the order classification once for copies and retries.
    bool PlayerOrderedEvent(PlayerbotAI* ai, ai::Event& event)
    {
        if (event.HasPlayerOrder())
            return event.IsPlayerOrder();
        if (!ai)
        {
            event.SetPlayerOrder(false);
            return false;
        }
        Player* const requester = event.getOwner();
        bool const ordered = ai::IsPlayerOrder(requester != nullptr, requester == ai->GetBot(),
            requester && (!requester->GetSession() || requester->GetSession()->IsBot()),
            event.getSource() == "tb run order");
        event.SetPlayerOrder(ordered);
        return ordered;
    }

    void NoteSlowRunnerVeto(PlayerbotAI* ai, ai::Action* action, std::string_view rule, Event& event)
    {
        if (action->getName() != "slow runner" || !TortoiseBots::run::BotInLiveRun(ai->GetBot()))
            return;
        ObjectGuid target = event.getSource() == "runner to slow" ? event.getObject() : ObjectGuid();
        if (target.IsEmpty())
            if (Unit* const runner = ai::RunnerGuardSlowTarget(ai, ai->GetBot()))
                target = runner->GetGUID();
        if (!target.IsEmpty())
            TortoiseBots::run::NoteRunnerGuard(ai->GetBot(), target, TortoiseBots::RunnerWatch::RunnerNote::SlowRefused,
                0, "veto: " + std::string(rule));
    }

    bool SpellActionOnCooldown(Player* bot, ai::Action* action)
    {
        ai::CastSpellAction* const cast = dynamic_cast<ai::CastSpellAction*>(action);
        uint32 const spellId = cast ? cast->GetSpellID() : 0;
        if (!bot || !spellId)
            return false;
        SpellInfo const* const info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        return info && bot->GetSpellHistory()->GetRemainingCooldown(info).count() > 0;
    }

    bool PlayerOpeningAllowsAction(PlayerbotAI* ai, Unit* opening, ai::Action* action, ai::Event const& event)
    {
        if (!opening || event.IsPlayerOrder())
            return true;
        Player* const bot = ai->GetBot();
        if (action->getName() == "select new target")
            return !bot->GetVictim() && !ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();

        Unit* const target = action->GetTarget();
        auto const* cast = dynamic_cast<ai::CastSpellAction const*>(action);
        SpellInfo const* const spell = cast ? sSpellMgr->GetSpellInfo(cast->GetSpellID(), DIFFICULTY_NONE) : nullptr;
        bool const taunt = spell && (cast->IsTaunt() || spell->HasAura(SPELL_AURA_MOD_TAUNT) ||
            spell->HasEffect(SPELL_EFFECT_ATTACK_ME));
        if (target && target != opening && target != bot && !sServerFacade.IsFriendlyTo(bot, target))
        {
            if (cast && target->IsAlive() && bot->IsValidAttackTarget(target) &&
                cast->StopsCastOf(target) && action->isPossible())
                return true;
            Unit* const hit = target->GetVictim();
            Player* const victim = hit ? hit->ToPlayer() : nullptr;
            return taunt && bot->GetVictim() == opening && victim && victim != bot &&
                victim->GetGroup() == bot->GetGroup();
        }

        if (!taunt || target != opening)
            return true;

        Unit* const victim = opening->GetVictim();
        return victim && victim != bot;
    }
}

#ifdef BUILD_ELUNA
#include "LuaEngine/LuaEngine.h"
#endif

using namespace ai;

namespace
{
// One check of one action node. The order mark set here is taken back and the node is freed on every way out, a throw
// included. Whoever frees the node or hands it on before that sets the pointer to nullptr.
class NodeCheck
{
public:
    explicit NodeCheck(ActionNode*& node) : node(node) { }
    ~NodeCheck()
    {
        Unmark();
        delete node;
        node = nullptr;
    }
    NodeCheck(NodeCheck const&) = delete;
    NodeCheck& operator=(NodeCheck const&) = delete;

    void Mark(Action* action, bool playerOrder)
    {
        marked = action;
        action->SetPlayerOrder(playerOrder);
    }

    void Unmark()
    {
        if (marked)
            marked->SetPlayerOrder(false);
        marked = nullptr;
    }

private:
    ActionNode*& node;
    Action* marked = nullptr;
};
}

// M1 decision trail: short engine-state label so TICK lines identify which of
// the four engines (combat/non-combat/dead/reaction) emitted a decision.
static const char* BotStateName(BotState state)
{
    switch (state)
    {
        case BotState::BOT_STATE_COMBAT: return "combat";
        case BotState::BOT_STATE_NON_COMBAT: return "non-combat";
        case BotState::BOT_STATE_DEAD: return "dead";
        case BotState::BOT_STATE_REACTION: return "reaction";
        default: return "all";
    }
}

Engine::Engine(PlayerbotAI* ai, AiObjectContext *factory, BotState state) : PlayerbotAIAware(ai), aiObjectContext(factory), state(state)
{
    lastRelevance = 0.0f;
    lastExecutedAction = nullptr;
}

bool ActionExecutionListeners::Before(Action* action, const Event& event)
{
    bool result = true;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        result &= (*i)->Before(action, event);
    }
    return result;
}

void ActionExecutionListeners::After(Action* action, bool executed, const Event& event)
{
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        (*i)->After(action, executed, event);
    }
}

void ActionExecutionListeners::Outcome(Action* action, ActionOutcome outcome, const Event& event, float baseRelevance, float relevance)
{
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        (*i)->Outcome(action, outcome, event, baseRelevance, relevance);
    }
}

bool ActionExecutionListeners::OverrideResult(Action* action, bool executed, const Event& event)
{
    bool result = executed;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        result = (*i)->OverrideResult(action, result, event);
    }
    return result;
}

bool ActionExecutionListeners::AllowExecution(Action* action, const Event& event)
{
    bool result = true;
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        result &= (*i)->AllowExecution(action, event);
    }
    return result;
}

ActionExecutionListeners::~ActionExecutionListeners()
{
    for (std::list<ActionExecutionListener*>::iterator i = listeners.begin(); i!=listeners.end(); i++)
    {
        delete *i;
    }
    listeners.clear();
}


Engine::~Engine(void)
{
    Reset();

    strategies.clear();
}

bool Engine::Reset()
{
    if (inDoNextAction)
    {
        reinitPending = true;
        LogAction("S:reinit deferred");
        return false;
    }

    ActionNode* action = NULL;
    do
    {
        action = queue.Pop();
        if (!action) break;
        delete action;
    } while (true);

    for (std::list<TriggerNode*>::iterator i = triggers.begin(); i != triggers.end(); i++)
    {
        TriggerNode* trigger = *i;
        delete trigger;
    }
    triggers.clear();
    triggerActionNames.clear();

    for (std::list<Multiplier*>::iterator i = multipliers.begin(); i != multipliers.end(); i++)
    {
        Multiplier* multiplier = *i;
        delete multiplier;
    }
    multipliers.clear();

    return true;
}
std::string Engine::FailureKey(Action* action, Event& event, ActionResult result) const
{
    uint64_t targetGuid = 0;
    if (Unit* target = action->GetTarget())
        targetGuid = GuidKeyCompat(target->GetGUID());
    // RPG actions expose self as target; distinguish their destination too.
    uint64_t destGuid = GuidKeyCompat(aiObjectContext->GetValue<GuidPosition>("rpg target")->Get());
    return ActionFailureBackoff::Key(action->getName(), event.getSource(), targetGuid, destGuid,
        static_cast<uint32_t>(result));
}

bool Engine::AllowBackgroundRetry(Action* action, Event& event) const
{
    Player* const bot = ai->GetBot();
    return sPlayerbotAIConfig.failedActionRetryBaseMs && sPlayerbotAIConfig.failedActionRetryMaxMs &&
        state == BotState::BOT_STATE_NON_COMBAT && bot && bot->IsAlive() && !bot->IsInCombat() &&
        !ai->HasRealPlayerMaster() && !ai->IsRealPlayer() && !ai->IsOwnedBot() &&
        !action->IsReaction() && !event.HasOwner() && event.getPacket().empty() &&
        action->getRelevance() < ACTION_HIGH;
}

bool Engine::IsFailureBackedOff(Action* action, Event& event) const
{
    // Nothing failed: no key to build (a target lookup, "rpg target" and five strings per candidate).
    if (!actionFailures.Size() || !AllowBackgroundRetry(action, event))
        return false;
    return actionFailures.IsBackedOff(FailureKey(action, event, ACTION_RESULT_FAILED),
        WorldTimer::getMSTime()) ||
        actionFailures.IsBackedOff(FailureKey(action, event, ACTION_RESULT_IMPOSSIBLE),
        WorldTimer::getMSTime());
}

void Engine::RecordFailure(Action* action, Event& event, ActionResult result)
{
    if (!AllowBackgroundRetry(action, event))
        return;
    actionFailures.Record(FailureKey(action, event, result), WorldTimer::getMSTime(),
        sPlayerbotAIConfig.failedActionRetryBaseMs, sPlayerbotAIConfig.failedActionRetryMaxMs,
        sPlayerbotAIConfig.failedActionCacheMaxEntries, sPlayerbotAIConfig.failedActionCacheTtlMs);

    if (sObservabilityEmitter.IsEnabled() && ai && ai->GetBot() && action)
    {
        Unit* target = action->GetTarget();
        std::string targetName = target ? target->GetName() : "";
        sObservabilityEmitter.OnActionFailed(ai->GetBot(), action->getName(), targetName);
    }
}

void Engine::NoteOutcome(Action* action, char result)
{
    if (!action)
        return;
    std::string const& name = action->getName();
    std::strncpy(lastOutcomeName, name.c_str(), sizeof(lastOutcomeName) - 1);
    lastOutcomeName[sizeof(lastOutcomeName) - 1] = '\0';
    lastOutcomeResult = result;
    // Only a verdict that says the action did not run carries a cast-check reason.
    lastOutcomeCastFail = (result == 'F' || result == 'I') ? static_cast<uint32>(ai->GetLastCastCheckFail()) : 0;
}

void Engine::ClearActionFailures(Action* action, Event& event)
{
    actionFailures.Clear(FailureKey(action, event, ACTION_RESULT_FAILED),
        FailureKey(action, event, ACTION_RESULT_IMPOSSIBLE));
}

void Engine::RefreshFailureContext()
{
    Player* const bot = ai->GetBot();
    if (!bot)
        return;
    // Any physical or resource change can unstick a failure: moved, looted,
    // healed, regained mana. Map changes clear through the transition path.
    if (failX != bot->GetPositionX() || failY != bot->GetPositionY() || failZ != bot->GetPositionZ() ||
        failMoney != bot->GetMoney() || failHealth != bot->GetHealth() ||
        failMana != bot->GetPower(POWER_MANA))
        actionFailures.ClearAll();
    failX = bot->GetPositionX(); failY = bot->GetPositionY(); failZ = bot->GetPositionZ();
    failMoney = bot->GetMoney(); failHealth = bot->GetHealth(); failMana = bot->GetPower(POWER_MANA);
    actionFailures.Prune(WorldTimer::getMSTime(), sPlayerbotAIConfig.failedActionCacheTtlMs);
}

void Engine::DrainQueue()
{
    ActionNode* node = NULL;
    do
    {
        node = queue.Pop();
        if (!node) break;
        delete node;
    } while (true);
}

void Engine::Init()
{
    if (!Reset())
        return;

    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        Strategy* strategy = i->second;
        strategy->InitMultipliers(multipliers, state);
        strategy->InitTriggers(triggers, state);
        std::vector<Multiplier*> modernMultipliers;
        strategy->InitMultipliers(modernMultipliers);
        for (Multiplier* multiplier : modernMultipliers)
            multipliers.push_back(multiplier);

        std::vector<TriggerNode*> modernTriggers;
        strategy->InitTriggers(modernTriggers);
        for (TriggerNode* trigger : modernTriggers)
            triggers.push_back(trigger);

        MultiplyAndPush(strategy->getDefaultActions(state), 0.0f, false, Event(), "default");
        MultiplyAndPush(strategy->getDefaultActions(), 0.0f, false, Event(), "default");
    }

    for (TriggerNode* node : triggers)
        for (NextAction* const* action = node->OwnActions(); action && *action; ++action)
            triggerActionNames.insert((*action)->getName());

    // M2 anchor: one line per graph rebuild so topology changes (and only
    // topology changes) are visible in the trail. Proves the no-op
    // property: a ChangeStrategy that leaves the signature unchanged runs
    // no rebuild and emits no anchor.
    LogAction("S:init done state=%s strats=%s triggers=%u multipliers=%u",
        BotStateName(state), StrategySignature().c_str(),
        (unsigned)triggers.size(), (unsigned)multipliers.size());

}

bool Engine::DoNextAction(Unit* unit, int depth, bool minimal, bool isStunned)
{
    auto* const turnCost = aiObjectContext->TurnCost();
    // Hot path: this tick line used to format + append + trim + detail-log on
    // every DoNextAction call. LogAction early-outs for groupless bots, but
    // only after that work; skip the call itself when it would be a no-op.
    // lastAction keeps every other PUSH/A/T line, so .bot action output is unchanged.
    if (!sPlayerbotAIConfig.logInGroupOnly || (ai->GetBot() && ai->GetBot()->GetGroup()))
        LogAction("--- AI Tick --- state=%s strats=%s", BotStateName(state), StrategySignature().c_str());
    if (sPlayerbotAIConfig.logValuesPerTick)
        LogValues();

    bool actionExecuted = false;
    ActionBasket* basket = NULL;

    // Issue #84 (P2): never run queued work while phased out of the world.
    // The ack path bumps the AI's transition generation (ticks are skipped
    // while teleporting), so arrival drains even for short same-map hops the
    // position detector cannot see. Map id + 3D continuity backstop transfers
    // the ack path never sees. Drain is local: no Reset()/Init() interplay,
    // strategies and triggers are untouched. Walking across zone lines
    // moves continuously and never drains.
    Player* const tickBot = ai->GetBot();
    if (!tickBot)
        return false;
    ++tick;
    uint32_t const tickMapId = tickBot->GetMapId();
    TransitionTracker::Event const transition = transitions.Update(tickBot->IsInWorld(),
        tickBot->IsBeingTeleported(), tickMapId,
        tickBot->GetPositionX(), tickBot->GetPositionY(), tickBot->GetPositionZ(),
        ai->GetTransitionGeneration());
    if (transition == TransitionTracker::AWAY)
        return false;
    if (transition != TransitionTracker::NONE)
    {
        LogAction("transition %d on map %u: draining %s queue", (int)transition, tickMapId, BotStateName(state));
        DrainQueue();
        actionFailures.ClearAll();
        meleeUselessTarget = 0;
    }
    RefreshFailureContext();

    bool const wasInDoNextAction = inDoNextAction;
    inDoNextAction = true;
    // A step that throws leaves through here (TbEngineBrain.cpp catches it): the tick's own marks do not outlive it, or
    // every later strategy change would stay deferred.
    TortoiseBots::orderguard::AtExit const tickMarks([this, wasInDoNextAction]
    {
        inDoNextAction = wasInDoNextAction;
        pushedEntries = nullptr;
        pushedFallbackEvent = nullptr;
        pushedKeepsRelevance = false;
    });

    // A stall inside this tick is a stall in one of the engine's own phases: name the phase the action follows below belongs to.
    triggerCheckCount = 0;
    TortoiseBots::perfguard::Work("engine", "tick", BotStateName(state), queue.Size(), triggerCheckCount);

    time_t currentTime = time(0);
    TortoiseBots::perfguard::Work("engine", "values", "", queue.Size(), triggerCheckCount);
    aiObjectContext->Update();
    // Force-rebuff cycle roll (donor RollBuffPendingCycle): the per-tick
    // "buff proposed / buff pending" flags clear at tick start so each tick
    // re-derives them from its own trigger evaluations and casts.
    aiObjectContext->GetValue<bool>("manual bool", "force rebuff buff proposed")->Set(false);
    aiObjectContext->GetValue<bool>("manual bool", "force rebuff buff pending")->Set(false);
    TortoiseBots::perfguard::Work("engine", "triggers.isactive", "", queue.Size(), triggerCheckCount);
    ProcessTriggers(minimal);
    TortoiseBots::perfguard::Work("engine", "defaults", "", queue.Size(), triggerCheckCount);
    PushDefaultActions();

    // A basket carried from an earlier tick may describe a world that is gone: keep a trigger
    // basket only while its source trigger is still active now, and a default only if this tick's
    // PushDefaultActions re-pushed it. Chains and orders stay until expiry. Runs before the why
    // snapshot so the trace does not list a candidate this tick already dropped.
    TortoiseBots::perfguard::Work("engine", "revalidate", "", queue.Size(), triggerCheckCount);
    RevalidateQueue();

    // `.bot why`: the tick's candidate set, taken before the loop so the work
    // the loop pushes itself (continuers, prerequisite requeues) is not
    // reported as an action that lost.
    if (TortoiseBots::WhyTraceService::Instance().Traces(ai))
    {
        TortoiseBots::perfguard::Work("engine", "why", "", queue.Size(), triggerCheckCount);
        std::vector<PendingAction> pending;
        queue.Snapshot(pending, 64);
        std::vector<std::pair<std::string, float>> snapshot;
        snapshot.reserve(pending.size());
        for (PendingAction const& entry : pending)
            snapshot.emplace_back(entry.name, entry.relevance);
        TortoiseBots::WhyTraceService::Instance().NoteTickStart(
            GuidKeyCompat(ai->GetBot()->GetGUID()), snapshot);
    }

    std::vector<Action*> modifiedActions;
    // Actions a multiplier VETOED (factor 0) in this tick. modifiedActions above exempts an
    // action from the multipliers once it has been re-queued with its lowered relevance -
    // fine for a lowered relevance, which travels with the re-queued basket, but the same
    // Action object also arrives in OTHER baskets of the same tick (as the prerequisite of
    // three different abilities, say), and those carried their original relevance straight
    // past every multiplier: a vetoed "reach melee" still ran as the prerequisite of
    // "melee", "shield bash" and "thunder clap". A veto holds for the whole tick.
    std::vector<Action*> vetoedActions;
    std::string slowRunnerVeto;

    int iterations = 0;
    Unit* const opening = ai->PlayerPullPriorityTarget();
    int iterationsPerTick = queue.Size() * (minimal ? (uint32)(sPlayerbotAIConfig.iterationsPerTick / 2) : sPlayerbotAIConfig.iterationsPerTick);
    do
    {
        TortoiseBots::perfguard::Work("engine", "select", "", queue.Size(), triggerCheckCount);
        // Issue #84: an action can teleport the bot (hearth, taxi, summon).
        // Stop the walk at that ownership boundary and mark the tracker away
        // so arrival drains even if the generation bump was somehow missed.
        // No reinit: queue stays for arrival.
        if (!tickBot->IsInWorld() || tickBot->IsBeingTeleported() || tickBot->GetMapId() != tickMapId)
        {
            transitions.NoteAway();
            LogAction("transition mid-walk: stopping %s queue", BotStateName(state));
            break;
        }
        basket = queue.Peek();
        if (basket)
        {
            if (TortoiseBots::perfguard::Recording())
                TortoiseBots::perfguard::Work("engine", "select", basket->getAction()->getName().c_str(),
                    queue.Size(), triggerCheckCount);
            float relevance = basket->getRelevance(), oldRelevance = relevance; // just for reference
            bool skipPrerequisites = basket->isSkipPrerequisites();
            Event event = basket->getEvent();
            // A lent entry ran at the lender's rank and event this tick. When it is requeued below (a prerequisite
            // retry), the requeue carries the same one-tick loan, so next tick it ranks as the chain asked.
            bool const wasLent = basket->isLent();
            float const ownRelevance = wasLent ? basket->getOwnRelevance() : 0.0f;
            Event ownEvent;
            if (wasLent)
                ownEvent = basket->getOwnEvent();
            // One helper for every push made from this entry (retry, prerequisites, alternatives, continuers): from a
            // lent entry they carry the loan for this tick only. Each stands for the chain's own rank (fallbackRel) and
            // event as its fallback, so one left queued past the tick never keeps the lender's priority or payload; a
            // continuer keeps its own configured rank (keepPushedRelevance), so its fallback rank is the rank it was
            // pushed at. A destination entry that is not ours is left alone (Queue::MarkLoan).
            auto pushWithLoan = [&](float pushRel, float fallbackRel, bool keepPushedRelevance, auto&& push)
            {
                std::vector<QueuePushInfo> pushed;
                if (wasLent)
                {
                    pushedEntries = &pushed;
                    pushedFallbackRelevance = fallbackRel;
                    pushedFallbackEvent = &ownEvent;
                    pushedKeepsRelevance = keepPushedRelevance;
                }
                push();
                pushedEntries = nullptr;
                pushedFallbackEvent = nullptr;
                pushedKeepsRelevance = false;
                for (QueuePushInfo const& pushInfo : pushed)
                {
                    float const pushedRel = keepPushedRelevance ? pushInfo.pushedRelevance : pushRel;
                    float const fallback = keepPushedRelevance ? pushInfo.pushedRelevance : fallbackRel;
                    queue.MarkLoan(pushInfo, pushedRel, fallback, ownEvent, tick);
                }
            };
            if (minimal && (relevance < 100))
            {
                // Queue::Peek returns the highest relevance basket, so every
                // remaining basket is also below the minimal cutoff. Defer the
                // queue intact rather than repeatedly peeking the same entry
                // until the iteration budget is exhausted.
                LogAction("minimal tick defers low-relevance queue");
                break;
            }
            // NOTE: queue.Pop() deletes basket
            ActionNode* actionNode = queue.Pop();
            NodeCheck check(actionNode);
            if (event.IsOwnerGone())
                continue;
            if (turnCost)
                ++turnCost->counts.actionsTried;
            // The candidate is the unit the timing names: its construction, usefulness check, multipliers,
            // prerequisites and possibility check all run under it, not under the action the loop ran
            // before.
            if (TortoiseBots::perfguard::Recording())
                TortoiseBots::perfguard::Work("engine", "check", actionNode->getName().c_str(),
                    queue.Size(), triggerCheckCount);
            Action* action = InitializeAction(actionNode);

            std::string actionName = (action ? action->getName() : "unknown");
            if (!event.getSource().empty())
                actionName += " <" + event.getSource() + ">";

            // E2E green: PerformanceMonitor stub

            if(action)
                action->setRelevance(relevance);

            if (!action)
            {
                if (sPlayerbotAIConfig.CanLogAction(ai, actionNode->getName(), false, ""))
                {
                    std::ostringstream out;
                    out << "try: ";
                    out << actionNode->getName();
                    out << " unknown (";

                    out << std::fixed << std::setprecision(3);
                    out << relevance << ")";

                    if (!event.getSource().empty())
                        out << " [" << event.getSource() << "]";

                    if (ai->GetMaster())
                    {
                        ai->TellPlayerNoFacing(ai->GetMaster(), out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
                    }
                    else
                    {
                        ai->GetBot()->Say(out.str(), (ai->GetBot()->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
                    }
                }
                LogAction("A:%s - UNKNOWN src=%s base=%.3f", actionNode->getName().c_str(), event.getSource().c_str(), relevance);
            }
            else
            {
                Unit* const reachTarget = state == BotState::BOT_STATE_COMBAT && !event.IsPlayerOrder() &&
                    action->getName() == "reach melee" ? action->GetTarget() : nullptr;
                uint64_t const meleeTarget = reachTarget ? GuidKeyCompat(reachTarget->GetGUID()) : 0;
                uint32_t const nowMs = meleeTarget ? WorldTimer::getMSTime() : 0;
                if (meleeTarget && meleeTarget == meleeUselessTarget && nowMs - meleeUselessMs < 250)
                    continue;
                bool isUseful = false;
                ai->ClearLastCastCheckFail();
                check.Mark(action, event.IsPlayerOrder());
                if ((!isStunned || action->isUsefulWhenStunned()) && TankFetchAllowsAction(ai->GetBot(), action, event))
                {
                    // E2E green: PerformanceMonitor stub
                    isUseful = action->isUseful() && PlayerOpeningAllowsAction(ai, opening, action, event);
// E2E green: pmo stub
                }
                else
                {
                    NoteSlowRunnerVeto(ai, action, "stunned", event);
                    NoteAreaRefusal(ai, action->getName(), "control");
                }
                check.Unmark();
                // The bot's own area channel runs on: its harmful spells wait (Action::HoldsForOwnAreaChannel).
                if (isUseful && action->HoldsForOwnAreaChannel(event.IsPlayerOrder()))
                {
                    NoteSlowRunnerVeto(ai, action, "own area channel", event);
                    NoteAreaRefusal(ai, action->getName(), "casting");
                    isUseful = false;
                }

                if (isUseful)
                {
                    if (std::find(vetoedActions.begin(), vetoedActions.end(), action) != vetoedActions.end())
                    {
                        relevance = 0.0f;
                        action->setRelevance(relevance);
                        if (!slowRunnerVeto.empty())
                            NoteSlowRunnerVeto(ai, action, slowRunnerVeto, event);
                        LogAction("A:%s - vetoed earlier this tick", action->getName().c_str());
                        NoteOutcome(action, 'V');
                    }
                    else if (std::find(modifiedActions.begin(), modifiedActions.end(), action) == modifiedActions.end())
                    {
                        for (std::list<Multiplier*>::iterator i = multipliers.begin(); i != multipliers.end(); i++)
                        {
                            Multiplier* multiplier = *i;
                            // M1 decision trail: record each multiplier that changes a
                            // candidate's relevance (factor != 1), not just the one
                            // that zeroes it. Silent factors are the usual reason a
                            // sensible rotation looks arbitrary in hindsight.
                            float beforeMult = relevance;
                            float factor = multiplier->GetValue(action);
                            relevance *= factor;

                            action->setRelevance(relevance);
                            if (factor != 1.0f)
                                LogAction("A:%s - MULT %s x%.3f (%.3f->%.3f)", action->getName().c_str(), multiplier->getName().c_str(), factor, beforeMult, relevance);
                            if (!relevance)
                            {
                                NoteAreaRefusal(ai, action->getName(),
                                    multiplier->getName() == "threat" ? "threat" : "veto");
                                LogAction("Multiplier %s made action %s useless", multiplier->getName().c_str(), action->getName().c_str());
                                if (action->getName() == "slow runner")
                                {
                                    slowRunnerVeto = multiplier->getName();
                                    NoteSlowRunnerVeto(ai, action, multiplier->getName(), event);
                                }
                                vetoedActions.push_back(action);
                                break;
                            }
                        }
                    }
                    // Issue #84 (P1): the backoff gate runs before
                    // prerequisites and the possibility check. A backing-off
                    // background action is dropped here (not executed, no
                    // alternatives, no prereq work). Its trigger re-fires
                    // while the cause persists, so execution resumes on
                    // expiry without queue churn.
                    if (IsFailureBackedOff(action, event))
                    {
                        NoteAreaRefusal(ai, action->getName(), "backoff");
                        if (relevance)
                            NoteSlowRunnerVeto(ai, action, "failure backoff", event);
                        LogAction("A:%s - BACKOFF src=%s base=%.3f eff=%.3f", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance);
                        NoteOutcome(action, 'V');
                        actionExecutionListeners.Outcome(action, ActionOutcome::Backoff, event, oldRelevance, relevance);
                        delete actionNode;
                        actionNode = nullptr;
                        continue;
                    }

                    ActionBasket* peekAction = queue.Peek();
                    if (relevance < oldRelevance && peekAction && peekAction->getRelevance() > relevance) //Relevance changed. Try again.
                    {
                        modifiedActions.push_back(action);
                        pushWithLoan(relevance, ownRelevance, false, [&]
                        {
                            PushAgain(actionNode, relevance, event);
                            actionNode = nullptr;
                        });
                        continue;
                    }

                    // A spell on its own cooldown cannot be cast after any prerequisite either: changing form for it only
                    // undoes the form the next row wants (live 2026-12-05: a balance druid swapped Moonkin and caster form
                    // every GCD for Nature's Swiftness on cooldown and cast no damage). Its alternatives still run.
                    if (!skipPrerequisites && SpellActionOnCooldown(ai->GetBot(), action))
                        skipPrerequisites = true;

                    if (!skipPrerequisites)
                    {
                        LogAction("A:%s - PREREQ src=%s base=%.3f eff=%.3f", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance);
                        NextAction** prerequisites = actionNode->getPrerequisites();
                        bool prerequisitesPushed = false;
                        pushWithLoan(static_cast<float>(relevance + 0.02), ownRelevance + 0.02f, false, [&]
                        {
                            prerequisitesPushed = MultiplyAndPush(prerequisites, relevance + 0.02, false, event, "prereq");
                        });
                        if (prerequisitesPushed)
                        {
                            NoteOutcome(action, 'P');
                            actionExecutionListeners.Outcome(action, ActionOutcome::Prereq, event, oldRelevance, relevance);
                            pushWithLoan(static_cast<float>(relevance + 0.01), ownRelevance, false, [&]
                            {
                                PushAgain(actionNode, relevance + 0.01, event);
                                actionNode = nullptr;
                            });
                            continue;
                        }
                    }

                    // E2E green: PerformanceMonitor stub
                    bool isPossible = action->isPossible();
// E2E green: pmo stub

                    if (isPossible && relevance)
                    {
                        // E2E green: PerformanceMonitor stub
                        action->BeforeExecute();
                        actionExecuted = ListenAndExecute(action, event);
// E2E green: pmo stub

#ifdef PLAYERBOT_ELUNA
                        // used by eluna
                        if (Eluna* e = ai->GetBot()->GetEluna())
                            e->OnActionExecute(ai, action->getName(), actionExecuted);
#endif

                        if (actionExecuted)
                        {
                            LogAction("A:%s - OK src=%s base=%.3f eff=%.3f", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance);
                            NoteOutcome(action, 'O');
                            actionExecutionListeners.Outcome(action, ActionOutcome::Ok, event, oldRelevance, relevance);
                            botdiag::CountAction(ai->GetBot() ? ai->GetBot()->GetClass() : 0, action->getName().c_str(), true);
                            ClearActionFailures(action, event);
                            pushWithLoan(0.0f, 0.0f, true, [&]
                            {
                                MultiplyAndPush(actionNode->getContinuers(), 0, false, event, "cont");
                            });
                            lastRelevance = relevance;
                            delete actionNode;
                            // A non-turn action falls through to the loop's common cleanup, which
                            // frees a non-null node again.
                            actionNode = nullptr;
                            if (action->ConsumesTurn())
                                break;
                        }
                        else
                        {
                            LogAction("A:%s - FAILED src=%s base=%.3f eff=%.3f%s", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance,
                                action->GetFailNote().c_str());
                            NoteOutcome(action, 'F');
                            actionExecutionListeners.Outcome(action, ActionOutcome::Failed, event, oldRelevance, relevance);
                            botdiag::CountAction(ai->GetBot() ? ai->GetBot()->GetClass() : 0, action->getName().c_str(), false);
                            RecordFailure(action, event, ACTION_RESULT_FAILED);
                            if (action->isAlternativeAllowed())
                                pushWithLoan(static_cast<float>(relevance + 0.03), ownRelevance + 0.03f, false, [&]
                                {
                                    MultiplyAndPush(actionNode->getAlternatives(), relevance + 0.03, false, event, "alt");
                                });
                        }
                    }
                    else
                    {
                        if (sPlayerbotAIConfig.CanLogAction(ai,actionNode->getName(), false, ""))
                        {
                            std::ostringstream out;
                            out << "try: ";
                            out << action->getName();
                            out << " impossible (";

                            out << std::fixed << std::setprecision(3);
                            out << action->getRelevance() << ")";

                            if (!event.getSource().empty())
                                out << " [" << event.getSource() << "]";

        if (ai->GetMaster())
                            {
                                ai->TellPlayerNoFacing(ai->GetMaster(), out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
                            }
                            else
                            {
                                ai->GetBot()->Say(out.str(), (ai->GetBot()->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
                            }
                        }
                        LogAction("A:%s - IMPOSSIBLE src=%s base=%.3f eff=%.3f", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance);
                        NoteOutcome(action, 'I');
                        // A possible action that got here had its relevance zeroed by a multiplier.
                        actionExecutionListeners.Outcome(action, isPossible ? ActionOutcome::Vetoed : ActionOutcome::Impossible, event, oldRelevance, relevance);
                        botdiag::CountAction(ai->GetBot() ? ai->GetBot()->GetClass() : 0, action->getName().c_str(), false);
                        RecordFailure(action, event, ACTION_RESULT_IMPOSSIBLE);
                        if (action->isAlternativeAllowed())
                            pushWithLoan(static_cast<float>(relevance + 0.03), ownRelevance + 0.03f, false, [&]
                            {
                                MultiplyAndPush(actionNode->getAlternatives(), relevance + 0.03, false, event, "alt");
                            });
                    }
                }
                else
                {
                    if (meleeTarget && ai->InPlayerLedDungeon())
                    {
                        meleeUselessTarget = meleeTarget;
                        meleeUselessMs = nowMs;
                    }
                    if (sPlayerbotAIConfig.CanLogAction(ai,actionNode->getName(), false, ""))
                    {
                        std::ostringstream out;
                        out << "try: ";
                        out << action->getName();
                        out << " useless (";

                        out << std::fixed << std::setprecision(3);
                        out << action->getRelevance() << ")";

                        if (!event.getSource().empty())
                            out << " [" << event.getSource() << "]";

        if (ai->GetMaster())
                        {
                            ai->TellPlayerNoFacing(ai->GetMaster(), out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
                        }
                        else
                        {
                            ai->GetBot()->Say(out.str(), (ai->GetBot()->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
                        }
                    }
                    lastRelevance = relevance;
                    LogAction("A:%s - USELESS src=%s base=%.3f eff=%.3f", action->getName().c_str(), event.getSource().c_str(), oldRelevance, relevance);
                    NoteOutcome(action, 'U');
                    actionExecutionListeners.Outcome(action, ActionOutcome::Useless, event, oldRelevance, relevance);
                    // An explicit `totem drop` places the whole ordered set: the
                    // 4 s drop stagger (CastTotemAction) refuses every slot queued
                    // behind the first as USELESS, and a queued action never
                    // retries — so without this only the first slot lands. While
                    // the drop is fresh the basket rides again with its reach
                    // chain intact; the stagger then places one slot per few
                    // ticks and the basket dies with the window. Decayed
                    // relevance keeps the rest of the tick's queue ahead of it.
                    if (ai && event.getSource() == "totem drop")
                    {
                        AiObjectContext* dropContext = ai->GetAiObjectContext();
                        ai::Value<time_t>* dropStamp = dropContext ?
                            dropContext->GetValue<time_t>("manual time", ai::TotemDropTimeKey()) : nullptr;
                        if (dropStamp && ai::TotemDropFresh(dropStamp->Get(), time(0)))
                        {
                            queue.Push(new ActionBasket(actionNode,
                                relevance > 1.0f ? relevance - 1.0f : relevance, false, event,
                                Origin::TotemRerun, WorldTimer::getMSTime(), tick));
                            actionNode = nullptr;
                        }
                    }
                }
            }
            if (actionNode)
                delete actionNode;
            actionNode = nullptr;
        }
    }
    while (basket && ++iterations <= iterationsPerTick);

    /*
    if (!basket)
    {
        lastRelevance = 0.0f;
        PushDefaultActions();
        if (queue.Peek() && depth < 2)
            return DoNextAction(unit, depth + 1, minimal, isStunned);
    }
    */

    // MEMORY FIX TEST
 /*   do {
        basket = queue.Peek();
        if (basket) {
            // NOTE: queue.Pop() deletes basket
            delete queue.Pop();
        }
    } while (basket);*/

    if (time(0) - currentTime > 1) {
        LogAction("too long execution");
    }

    if (!actionExecuted)
        LogAction("no actions executed");

    queue.RemoveExpired();

    inDoNextAction = wasInDoNextAction;
    if (!inDoNextAction && reinitPending)
    {
        reinitPending = false;
        Init();
    }

    return actionExecuted;
}

ActionNode* Engine::CreateActionNode(const std::string& name)
{
    // The strategy factories build a fresh node on every GetAction() call (and the walk over every strategy
    // and factory costs a map lookup each), so the engine keeps one prototype per name and hands out copies.
    // A null prototype remembers "no strategy defines a node for this name". The creators are pure functions
    // of the name, so the answer only changes when the attached strategy set does (see the clear() calls).
    auto found = actionNodePrototypes.find(name);
    if (found == actionNodePrototypes.end())
    {
        // Action names can come from chat commands: keep the cache bounded.
        if (actionNodePrototypes.size() >= kMaxActionNodePrototypes)
            actionNodePrototypes.clear();

        std::unique_ptr<ActionNode> prototype;
        for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
        {
            Strategy* strategy = i->second;
            prototype.reset(strategy->GetAction(name));
            if (prototype)
            {
                break;
            }
        }

        // A kit's school-switch filler row ("shadow bolt filler", issue #48) is the plain action's node under its own name,
        // so its alternatives (wand, Smite) are the plain action's.
        if (!prototype)
        {
            std::string const base = SchoolFillerBase(name);
            if (!base.empty())
            {
                for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
                {
                    std::unique_ptr<ActionNode> plain(i->second->GetAction(base));
                    if (plain)
                    {
                        prototype.reset(new ActionNode(*plain, name));
                        break;
                    }
                }
            }
        }

        found = actionNodePrototypes.emplace(name, std::move(prototype)).first;
    }

    // Every caller either queues the node (Engine::Reset deletes it when the
    // queue drains) or deletes it outright, so the engine must own what it gets
    // back: always a copy, never the prototype. (Handing out a node that a
    // strategy factory kept and then deleting it once double-freed it - issue:
    // .bot action commands killed the world server with heap corruption.)
    if (found->second)
        return new ActionNode(*found->second);

    return new ActionNode(name);
}

bool Engine::MultiplyAndPush(NextAction** actions, float forceRelevance, bool skipPrerequisites, const Event& sourceEvent, const char* pushType, Trigger* source)
{
    auto* const turnCost = aiObjectContext->TurnCost();
    bool pushed = false;
    Origin const origin = OriginFromPushType(pushType);
    Event event(sourceEvent);
    PlayerOrderedEvent(ai, event);
    uint32_t const nowMs = WorldTimer::getMSTime();
    bool const triggerHandlers = source != nullptr;
    bool const defaultHandlers = !triggerHandlers && strcmp(pushType, "default") == 0;
    if (actions)
    {
        for (int j=0; actions[j]; j++)
        {
            NextAction* nextAction = actions[j];
            if (nextAction)
            {
                if (triggerHandlers && TortoiseBots::perfguard::Recording())
                    TortoiseBots::perfguard::Work("engine", "triggers.handlers", nextAction->getName().c_str(),
                        queue.Size(), triggerCheckCount);
                else if (defaultHandlers && TortoiseBots::perfguard::Recording())
                    TortoiseBots::perfguard::Work("engine", "defaults", nextAction->getName().c_str(),
                        queue.Size(), triggerCheckCount);
                ActionNode* actionNode = CreateActionNode(nextAction->getName());
                InitializeAction(actionNode);

                bool shouldPush = false;
                float k = nextAction->getRelevance();
                if (forceRelevance > 0.0f)
                {
                    k = forceRelevance;
                }
                else if (strcmp(pushType, "default") == 0)
                {
                    k -= 200.0f;
                    shouldPush = true;
                }
                else if (strcmp(pushType, "prereq") == 0 || strcmp(pushType, "alt") == 0 || strcmp(pushType, "again") == 0)
                {
                    k = forceRelevance;
                    shouldPush = true;
                }

                if (!shouldPush)
                {
                    shouldPush = k > 0.0f;
                }

                if (shouldPush)
                {
                    LogAction("PUSH:%s - %f (%s) src=%s", actionNode->getName().c_str(), k, pushType, event.getSource().c_str());
                    QueuePushInfo pushInfo;
                    pushInfo.pushedRelevance = k;
                    ActionBasket* const pushBasket = new ActionBasket(actionNode, k, skipPrerequisites, event, origin, nowMs, tick, source);
                    if (pushedEntries && pushedFallbackEvent)
                        pushBasket->setBorrowed(pushedKeepsRelevance ? k : pushedFallbackRelevance, *pushedFallbackEvent);
                    auto const entryId = turnCost ? pushBasket->getEntryId() : 0;
                    auto const* queued =
                        queue.Push(pushBasket, pushedEntries ? &pushInfo : nullptr, triggerHandlers || defaultHandlers,
                            triggerCheckCount);
                    if (turnCost)
                    {
                        ++turnCost->counts.pushes;
                        turnCost->counts.pushMerged += queued->getEntryId() != entryId;
                    }
                    if (triggerHandlers && TortoiseBots::perfguard::Recording())
                        TortoiseBots::perfguard::Work("engine", "triggers.handlers", nextAction->getName().c_str(),
                            queue.Size(), triggerCheckCount);
                    else if (defaultHandlers && TortoiseBots::perfguard::Recording())
                        TortoiseBots::perfguard::Work("engine", "defaults", nextAction->getName().c_str(),
                            queue.Size(), triggerCheckCount);
                    if (pushedEntries)
                        pushedEntries->push_back(pushInfo);
                    pushed = true;
                }
                else
                {
                    delete actionNode;
                }

                delete nextAction;
            }
            else
                break;
        }
        delete[] actions;
    }
    return pushed;
}

bool Engine::MultiplyAndPush(const std::vector<NextAction>& actions, float forceRelevance,
                             bool skipPrerequisites, const Event& event, const char* pushType, Trigger* source)
{
    // Most strategies have no default actions: no array for nothing.
    if (actions.empty())
        return false;

    NextAction** compatibleActions = new NextAction*[actions.size() + 1];
    size_t index = 0;
    for (const NextAction& action : actions)
        compatibleActions[index++] = new NextAction(action);

    compatibleActions[index] = NULL;
    return MultiplyAndPush(compatibleActions, forceRelevance, skipPrerequisites, event, pushType, source);
}

ActionResult Engine::ExecuteAction(const std::string& name, Event& event)
{
    if (auto* const turnCost = aiObjectContext->TurnCost())
        ++turnCost->counts.actionsTried;
    ActionResult actionResult = ACTION_RESULT_UNKNOWN;
    ActionNode* actionNode = CreateActionNode(name);
    if (actionNode)
    {
        NodeCheck check(actionNode);
        // An explicit action runs inside whatever step asked for it: its own name is the mark for the
        // length of the call, and the caller's mark comes back when it returns.
        TortoiseBots::perfguard::ScopedWork perfWork("engine", "check", name.c_str());
        // E2E green: PerformanceMonitor stub
        Action* action = InitializeAction(actionNode);
        if (action)
        {
            // Issue #84: an explicit command acts without delay, even when
            // the same background action is backing off. No backoff gate on
            // this path by design.
            ClearActionFailures(action, event);
            // E2E green: PerformanceMonitor stub
            // A player's own order (`do blizzard`) is carried out: isUseful knows it is one.
            bool const ordered = PlayerOrderedEvent(ai, event);
            check.Mark(action, ordered);
            bool isUseful = TankFetchAllowsAction(ai->GetBot(), action, event) && action->isUseful() &&
                PlayerOpeningAllowsAction(ai, ai->PlayerPullPriorityTarget(), action, event);
            check.Unmark();
            if (isUseful && action->HoldsForOwnAreaChannel(ordered))
            {
                NoteSlowRunnerVeto(ai, action, "own area channel", event);
                isUseful = false;
            }
// E2E green: pmo stub

            if (isUseful)
            {
                // E2E green: PerformanceMonitor stub
                bool isPossible = action->isPossible();
// E2E green: pmo stub

                if (isPossible)
                {
                    action->MakeVerbose(event.getOwner() != nullptr);
                    // E2E green: PerformanceMonitor stub
                    Spell const* const channelBefore = ai->GetBot()->GetCurrentSpell(CURRENT_CHANNELED_SPELL);
                    bool executionResult = ListenAndExecute(action, event);
                    if (ordered)
                        ai->NoteOrderedChannel(channelBefore);
// E2E green: pmo stub

                    MultiplyAndPush(action->getContinuers(), 0.0f, false, event, "cont");
                    actionResult = executionResult ? ACTION_RESULT_OK : ACTION_RESULT_FAILED;
                    botdiag::CountAction(ai->GetBot() ? ai->GetBot()->GetClass() : 0, action->getName().c_str(), executionResult);
                }
                else
                {
                    actionResult = ACTION_RESULT_IMPOSSIBLE;
                    botdiag::CountAction(ai->GetBot() ? ai->GetBot()->GetClass() : 0, action->getName().c_str(), false);
                }
            }
            else
            {
                actionResult = ACTION_RESULT_USELESS;
            }
        }
    }

    return actionResult;
}

bool Engine::QueueAction(const std::string& name, float relevance, const Event& sourceEvent)
{
    Event event(sourceEvent);
    PlayerOrderedEvent(ai, event);
    ActionNode* actionNode = CreateActionNode(name);
    if (!actionNode)
        return false;

    if (!InitializeAction(actionNode))
    {
        delete actionNode;
        return false;
    }

    queue.Push(new ActionBasket(actionNode, relevance, false, event, Origin::Explicit,
        WorldTimer::getMSTime(), tick));
    return true;
}

bool Engine::CanExecuteAction(const std::string& name, bool isUseful, bool isPossible, bool playerOrder)
{
    bool result = true;
    ActionNode* actionNode = CreateActionNode(name);
    if (actionNode)
    {
        NodeCheck check(actionNode);
        Action* action = InitializeAction(actionNode);
        if (action)
        {
            check.Mark(action, playerOrder);
            if (isUseful)
            {
                result &= action->isUseful();
            }

            if (isPossible)
            {
                result &= action->isPossible();
            }
        }
    }

    return result;
}

void Engine::addStrategy(const std::string& name)
{
    std::string const signatureBefore = StrategySignature();

    // The second argument means "rebuild now", and initMode means the opposite
    // - hold rebuilds back until the bulk change is done - so passing one as
    // the other had it exactly backwards. Neither removal needs its own
    // rebuild: they belong to this add, which rebuilds once at the end.
    removeStrategy(name, false);

    Strategy* strategy = aiObjectContext->GetStrategy(name);
    if (strategy)
    {
        std::set<std::string> siblings = aiObjectContext->GetSiblingStrategy(name);
        for (std::set<std::string>::iterator i = siblings.begin(); i != siblings.end(); i++)
        {
            removeStrategy(*i, false);
        }

        LogAction("S:+%s", strategy->getName().c_str());
        strategies[strategy->getName()] = strategy;
        actionNodePrototypes.clear();
        strategy->OnStrategyAdded(state);
    }

    // Init() empties the action queue, so only pay it when the strategy set
    // actually moved. Re-adding a strategy the engine already carries used to
    // wipe the queue for nothing.
    if (!initMode && StrategySignature() != signatureBefore)
    {
        Init();
    }
}

void Engine::addStrategies(std::string first, ...)
{
	addStrategy(first);

	va_list vl;
	va_start(vl, first);

	const char* cur;
	do
	{
		cur = va_arg(vl, const char*);
		if (cur)
			addStrategy(cur);
	}
	while (cur);

	va_end(vl);
}

bool Engine::removeStrategy(const std::string& name, bool init)
{
    std::map<std::string, Strategy*>::iterator i = strategies.find(name);
    if (i == strategies.end())
        return false;

    LogAction("S:-%s", name.c_str());
    i->second->OnStrategyRemoved(state);
    strategies.erase(i);
    actionNodePrototypes.clear();

    if (init)
    {
        Init();
    }

    return true;
}

void Engine::removeAllStrategies()
{
    strategies.clear();
    actionNodePrototypes.clear();
    Init();
}

void Engine::toggleStrategy(const std::string& name)
{
    if (!removeStrategy(name, !initMode))
        addStrategy(name);
}

bool Engine::HasStrategy(const std::string& name)
{
    return strategies.find(name) != strategies.end();
}

Strategy* Engine::GetStrategy(const std::string& name) const
{
    auto i = strategies.find(name);
    if (i != strategies.end())
    {
        return i->second;
    }

    return nullptr;
}

void Engine::ProcessTriggers(bool minimal)
{
    auto* const turnCost = aiObjectContext->TurnCost();
    bool const sampleTriggers = turnCost && turnCost->sampleTriggers;
    triggerCheckCount = 0;
    bool checkedAll = false;
    TortoiseBots::orderguard::AtExit const resetTriggers([this, &checkedAll]
    {
        for (TriggerNode* node : triggers)
        {
            Trigger* trigger = node ? node->getTrigger() : nullptr;
            if (trigger)
                trigger->Reset();
        }
        // An external order can reach a trigger before this engine resolves its node.
        if (!checkedAll)
            aiObjectContext->ResetExternalTriggers();
    });
    for (TriggerNode* node : triggers)
    {
        if (!node)
            continue;

        Trigger* trigger = node->getTrigger();
        if (!trigger)
        {
            uint32 const generation = aiObjectContext->TriggerContextGeneration();
            if (node->isMissing(generation))
                continue;
            trigger = aiObjectContext->GetTrigger(node->getName());
            node->setTrigger(trigger);
            if (!trigger)
            {
                node->setMissing(generation);
                continue;
            }
        }

        if (trigger->IsAlreadyTriggered() || trigger->needCheck())
        {
            if (minimal && node->getFirstRelevance() < 100)
                continue;
            ++triggerCheckCount;
            // The one mark of a checked trigger, ahead of every Check (an override's own reads too): BOTHANG and BOTSLOW
            // name it. A row whose turn is not due gets none, the pass mark "triggers.isactive" covers the walk.
            if (TortoiseBots::perfguard::Recording())
                TortoiseBots::perfguard::Work("engine", "triggers.isactive", trigger->getName().c_str(),
                    queue.Size(), triggerCheckCount);
            // E2E green: PerformanceMonitor stub
            auto const start = sampleTriggers ? turncost::Clock::now() : turncost::Clock::time_point{};
            Event event = trigger->Check();
            if (turnCost)
            {
                if (sampleTriggers)
                    turnCost->counts.NoteTrigger(trigger->TurnCostName(), turncost::Clock::now() - start);
                ++turnCost->counts.triggers;
                turnCost->counts.triggerHits += !!event;
            }

#ifdef PLAYERBOT_ELUNA
            // used by eluna
            if (Eluna* e = ai->GetBot()->GetEluna())
                e->OnTriggerCheck(ai, trigger->getName(), !event ? false : true);
#endif

            if (!event || event.IsOwnerGone())
                continue;

            // Force-rebuff mark on fire (donor Engine.cpp:488-489): a buff
            // trigger that produced an event this tick counts as proposed
            // buff work. BuffTrigger::IsActive deliberately does NOT mark —
            // subclasses add post-gates (greater-aura vetoes) after it that
            // can still refuse, and a mark there would veto heals / hold the
            // ready reply with no work queued. Window read mirrors the
            // IsActive gate (OOC + pending); the tick-start roll clears it.
            if (trigger->IsBuffTrigger() && !trigger->IsDebuffTrigger() && ai->GetBot() && !ai->GetBot()->IsInCombat())
            {
                uint32 beginMs = aiObjectContext->GetValue<int32>("manual int", "force rebuff begin ms")->Get();
                if (beginMs && ai::ForceRebuffPending(beginMs, WorldTimer::getMSTime()))
                    aiObjectContext->GetValue<bool>("manual bool", "force rebuff buff proposed")->Set(true);
            }
            MultiplyAndPush(node->getHandlers(), 0.0f, false, event,
                trigger->IsExternalEvent() ? "command" : "trigger", trigger);
            LogAction("T:%s src=%s", trigger->getName().c_str(), event.getSource().c_str());
        }
    }
    checkedAll = true;
}

void Engine::PushDefaultActions()
{
    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        if (TortoiseBots::perfguard::Recording())
            TortoiseBots::perfguard::Work("engine", "defaults", i->first.c_str(), queue.Size(), triggerCheckCount);
        Strategy* strategy = i->second;
        MultiplyAndPush(strategy->getDefaultActions(state), 0.0f, false, Event(), "default");
        MultiplyAndPush(strategy->getDefaultActions(), 0.0f, false, Event(), "default");
    }
}

void Engine::RevalidateQueue()
{
    auto* const turnCost = aiObjectContext->TurnCost();
    bool const sampleTriggers = turnCost && turnCost->sampleTriggers;
    // One IsActive() per trigger per sweep: several rows can push the same
    // trigger's actions, and an active check is not necessarily cheap.
    std::unordered_map<Trigger*, bool> active;
    queue.RemoveIf([&](ActionBasket* basket)
    {
        bool const seenThisTick = basket->getLastSeenTick() >= tick;
        // A lent boost lasts only the tick its trigger/default lent it (any other refresh does not extend it): the
        // chain's own relevance and event come back.
        if (basket->isLent() && basket->getLentTick() < tick)
            basket->restoreLent();
        bool sourceActive = false;
        if (!seenThisTick && basket->getOrigin() == Origin::Trigger)
        {
            Trigger* const source = basket->getSource();
            std::unordered_map<Trigger*, bool>::iterator found = active.find(source);
            if (found == active.end())
            {
                if (source && TortoiseBots::perfguard::Recording())
                    TortoiseBots::perfguard::Work("engine", "triggers.stale", source->getName().c_str(),
                        queue.Size(), triggerCheckCount);
                auto const start = sampleTriggers && source ? turncost::Clock::now() : turncost::Clock::time_point{};
                bool const hit = source && source->IsActive();
                if (turnCost && source)
                {
                    if (sampleTriggers)
                        turnCost->counts.NoteTrigger(source->TurnCostName(), turncost::Clock::now() - start);
                    ++turnCost->counts.triggers;
                    turnCost->counts.triggerHits += hit;
                }
                found = active.emplace(source, hit).first;
                if (source && TortoiseBots::perfguard::Recording())
                    TortoiseBots::perfguard::Work("engine", "revalidate", "", queue.Size(), triggerCheckCount);
            }
            sourceActive = found->second;
        }
        return !BasketSurvivesRevalidation(basket->getOrigin(), seenThisTick, sourceActive);
    });
}

std::string Engine::ListStrategies()
{
    std::string s;
    if (strategies.empty())
        return s;

    for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
    {
        s.append(i->first);
        s.append(", ");
    }
    return s.substr(0, s.length() - 2);
}

std::list<std::string_view> Engine::GetStrategies()
{
    std::list<std::string_view> result;
    for (const auto& strategy : strategies)
    {
        result.push_back(strategy.first);
    }
    return result;
}

void Engine::PushAgain(ActionNode* actionNode, float relevance, const Event& event)
{
    NextAction** nextAction = new NextAction*[2];
    nextAction[0] = new NextAction(actionNode->getName(), relevance);
    nextAction[1] = NULL;
    MultiplyAndPush(nextAction, relevance, true, event, "again");
    delete actionNode;
}

bool Engine::ContainsStrategy(StrategyType type)
{
	for (std::map<std::string, Strategy*>::iterator i = strategies.begin(); i != strategies.end(); i++)
	{
		Strategy* strategy = i->second;
		if (strategy->GetType() & type)
			return true;
	}
	return false;
}

Action* Engine::InitializeAction(ActionNode* actionNode)
{
    Action* action = actionNode->getAction();
    if (!action)
    {
        action = aiObjectContext->GetAction(actionNode->getName());
        actionNode->setAction(action);
    }

    if (action)
    {
        action->SetReaction(false);
    }

    return action;
}

bool Engine::ListenAndExecute(Action* action, Event& event)
{
    if (event.IsOwnerGone())
        return false;
    // The mark a BOTSLOW/BOTHANG line carries while the action runs: its name, kept until the next phase sets one.
    // getName() returns a copy, so the name is only built while the guard records.
    if (TortoiseBots::perfguard::Recording())
        TortoiseBots::perfguard::Work("engine", "action", action->getName().c_str(),
            queue.Size(), triggerCheckCount);
    bool actionExecuted = false;
    Action* prevExecutedAction = lastExecutedAction;
    std::string lastActionName = prevExecutedAction ? prevExecutedAction->getName() : "";
    if (actionExecutionListeners.Before(action, event))
    {
        ai->SetLastEvent(event);
        if (sPlayerbotAIConfig.CanLogAction(ai, action->getName(), true, lastActionName))
        {
            sLog.outString("TortoiseBots AI: Engine executing Action=%s Trigger=%s bot=%s",
            action->getName().c_str(), event.getSource().c_str(), CStrCompat(ai->GetBot()->GetName()));
        }
        if (actionExecutionListeners.AllowExecution(action, event))
        {
            auto* const turnCost = aiObjectContext->TurnCost();
            if (turnCost)
                ++turnCost->counts.actionsRun;
            actionExecuted = action->Execute(event);
            if (!event.IsPlayerOrder())
                if (Unit* const opening = ai->PlayerPullPriorityTarget(); opening && ai->GetBot()->GetVictim() == opening &&
                    ai->GetBot()->GetTarget() != opening->GetGUID())
                    ai->GetBot()->SetSelection(opening->GetGUID());
        }
        else
        {
            NoteSlowRunnerVeto(ai, action, "action listener permission", event);
            actionExecuted = true;
        }
        if (actionExecuted)
        {
            if (action->ConsumesTurn())
            {
                ai->SetActionDuration(action, event.IsPlayerOrder());
                lastExecutedAction = action;
                lastExecutedTrigger = event.getSource();
            }
        }
    }
    else
        NoteSlowRunnerVeto(ai, action, "action listener before execution", event);

    if (sPlayerbotAIConfig.CanLogAction(ai, action->getName(), true, lastActionName))
    {
        std::ostringstream out;
        out << "do: ";
        out << action->getName();
        if (actionExecuted)
            out << " 1 (";
        else
            out << " 0 (";

        out << std::fixed << std::setprecision(2);
        out << action->getRelevance() << ")";

        if(!event.getSource().empty())
            out << " [" << event.getSource() << "]";

        if (actionExecuted)
        {
            const uint32 actionDuration = action->GetDuration();
            if (actionDuration > 0)
            {
                out << " (duration: " << ((float)actionDuration / static_cast<float>(IN_MILLISECONDS)) << "s)";
            }
        }

        if (ai->GetMaster())
        {
            ai->TellPlayerNoFacing(ai->GetMaster(), out, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, false);
        }
        else
        {
            ai->GetBot()->Say(out.str(), (ai->GetBot()->GetTeam() == ALLIANCE ? LANG_COMMON : LANG_ORCISH));
        }
    }

    if (ai->HasStrategy("debug threat", BotState::BOT_STATE_NON_COMBAT))
    {
        std::ostringstream out;
        AiObjectContext* context = ai->GetAiObjectContext();

        float deltaThreat = LOG_AI_VALUE(float, "my threat::current target")->GetDelta(5.0f);

        float currentThreat = AI_VALUE2(float, "my threat", "current target");
        float tankThreat = AI_VALUE2(float, "tank threat", "current target");
        float relThreat = AI_VALUE2(uint8, "threat", "current target");

        out << "threat: " << int32(currentThreat)<< "+" << int32(deltaThreat) << " / " << int32(tankThreat) << " ||| " << relThreat;

        ai->TellPlayerNoFacing(ai->GetMaster(), out);
    }

    actionExecuted = actionExecutionListeners.OverrideResult(action, actionExecuted, event);
    actionExecutionListeners.After(action, actionExecuted, event);
    return actionExecuted;
}

void Engine::LogAction(const char* format, ...)
{
    Player* bot = ai->GetBot();
    bool const logged = !sPlayerbotAIConfig.logInGroupOnly || bot->GetGroup();
    // Formatting every line of every turn is for a reader: the log (above), or `debug action` and the run trace, which
    // read the last lines of a bot nobody groups only once they have asked. What is no longer written is dropped, so
    // nobody is handed an old fight's lines as current ones.
    if (!logged && !ai->ActionTextAsked())
    {
        lastAction.clear();
        return;
    }

    char buf[1024];

    va_list ap;
    va_start(ap, format);
    vsnprintf(buf, sizeof(buf), format, ap);
    va_end(ap);
    lastAction += "|";
    lastAction += buf;
    if (lastAction.size() > 512)
    {
        lastAction = lastAction.substr(512);
        size_t pos = lastAction.find("|");
        lastAction = (pos == std::string::npos ? "" : lastAction.substr(pos));
    }

    if (!logged)
        return;

    sLog.outDetail( "%s %s", CStrCompat(bot->GetName()), buf);

    // BotActionLog tee: every PUSH/A/Tick line also lands in the bot's
    // per-bot file under <LogsDir>/bots (logs/bots when LogsDir is empty)
    // when AiPlayerbot.EnableActionLog=1.
    // Tag heuristic extracts the first colon-prefix from `buf` so the
    // per-bot log gets useful tags (PUSH / A / T / etc.) instead of
    // a single "ACTION".
    const char* tag = "ENGINE";
    if (strncmp(buf, "PUSH:", 5) == 0)             tag = "PUSH";
    else if (strncmp(buf, "A:", 2) == 0)           tag = "ACTION";
    else if (strncmp(buf, "T:", 2) == 0)           tag = "TRIGGER_REASON";
    else if (strncmp(buf, "--- AI Tick", 11) == 0) tag = "TICK";
    else if (strncmp(buf, "no actions", 10) == 0)  tag = "NO_ACTION";
    ai::botdiag::BotActionLog::Write(ai, tag, "%s", buf);
}

void Engine::ChangeStrategy(const std::string& names)
{
    std::vector<std::string> splitted = split(names, ',');

    // Each entry would otherwise rebuild every strategy's triggers, although
    // only the set left at the end matters. Hold the rebuilds back for the
    // whole list and do one afterwards - the same thing
    // PlayerbotAI::ResetStrategies does around its bulk change.
    std::string const signatureBefore = StrategySignature();

    bool const wasInitMode = initMode;
    initMode = true;
    // Also when a strategy's name cannot be read: an engine left in init mode never rebuilds again.
    TortoiseBots::orderguard::AtExit restoreInitMode([this, wasInitMode] { initMode = wasInitMode; });

    for (std::vector<std::string>::iterator i = splitted.begin(); i != splitted.end(); i++)
    {
        const char* name = i->c_str();
        switch (name[0])
        {
            case '+':
            {
                addStrategy(name+1);
                break;
            }
            case '-':
            {
                removeStrategy(name+1, false);
                break;
            }
            case '~':
            {
                toggleStrategy(name+1);
                break;
            }
        }
    }

    initMode = wasInitMode;

    // Caller is in a bulk change of its own - it will rebuild when it is done.
    //
    // The signature guard is what keeps a no-op change cheap. Init() calls
    // Reset(), which drains `queue` outright - so a ChangeStrategy issued from
    // inside an action's Execute() destroys every basket DoNextAction has not
    // popped yet, and the do-while at :326 exits on a null Peek(). BGTactics
    // fires exactly that: `ai->ChangeStrategy("-buff", BOT_STATE_NON_COMBAT)`
    // (BattleGroundTactics.cpp:2716-2718) on every tick of a battleground in
    // progress, whether or not "buff" is still attached. In WSG that ran on the
    // relevance-70 `bg check flag` action and killed the rest of the tick, so
    // `bg move to objective` at relevance 1.0 was queued 23,908 times and
    // popped none.
    if (!initMode && StrategySignature() != signatureBefore)
        Init();
}

std::string Engine::StrategySignature() const
{
    // strategies is an ordered map, so equal sets give equal strings.
    std::string signature;
    for (std::map<std::string, Strategy*>::const_iterator i = strategies.begin(); i != strategies.end(); ++i)
    {
        signature += i->first;
        signature += "|";
    }

    return signature;
}

void Engine::PrintStrategies(Player* requester, const std::string& engineType)
{
    std::string engineStrategies = engineType;
    engineStrategies.append(" Strategies: ");
    engineStrategies.append(ListStrategies());
    ai->TellPlayer(requester, engineStrategies, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, true, true);
}

void Engine::LogValues()
{
    Player* bot = ai->GetBot();
    if (sPlayerbotAIConfig.logInGroupOnly && !bot->GetGroup())
        return;

    std::string text = ai->GetAiObjectContext()->FormatValues();
    sLog.outDebug( "Values for %s: %s", CStrCompat(bot->GetName()), text.c_str());
}
