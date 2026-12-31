
#include "playerbot/playerbot.h"
#include "host/TbAoeKeepLanding.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/policy/combat/CombatIdlePolicy.h"
#include "playerbot/strategy/generic/PullStrategy.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/values/TankTargetValue.h"
#include "playerbot/strategy/values/PossibleTargetsValue.h"
#include "playerbot/SeekWalkoutPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "BotStateTriggers.h"

using namespace ai;

bool CombatStartTrigger::IsActive()
{
    if (!ai->IsStateActive(BotState::BOT_STATE_COMBAT) && !ai->IsStateActive(BotState::BOT_STATE_DEAD))
    {
        // A live hostile already swinging or casting at the bot: no wait for the cached attacker list, which refreshes every
        // few seconds (arena 2026-12-05: a bot took 30% of its health before it noticed the attack).
        for (Unit* attacker : bot->getAttackers())
            if (attacker && attacker->IsAlive() && attacker->IsHostileTo(bot) && !ai->WalkIgnoresUnattackable(attacker))
                return true;
        NoticePlayerPull();
        if (Unit* const opened = ai->PlayerPullTarget())
            if (AI_VALUE(Unit*, "tank target") == opened)
                return true;
        // Check if any member of the group (near this bot) is getting attacked
        return AI_VALUE(bool, "has attackers");
    }

    return false;
}

void CombatStartTrigger::NoticePlayerPull()
{
    Group* const group = bot->GetGroup();
    if (!group || bot->InBattleground() || !ai->IsTank(bot))
        return;

    // The players' own attacker sets: no unit scan.
    std::vector<ObjectGuid> onPlayers;
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member || member == bot || !member->GetSession() || member->GetSession()->IsBot() || !member->IsInWorld() ||
            member->GetMap() != bot->GetMap() || !sServerFacade.IsAlive(member))
            continue;
        for (Unit* attacker : member->getAttackers())
        {
            if (!attacker || !attacker->IsInWorld())
                continue;
            Creature const* const creature = attacker->ToCreature();
            PlayerAttackerFacts enemy;
            enemy.alive = sServerFacade.IsAlive(attacker);
            enemy.hostile = !sServerFacade.IsFriendlyTo(bot, attacker);   // a neutral beast he hit fights too
            enemy.leftAlone = (creature && creature->IsInEvadeMode()) || ai->WalkIgnoresUnattackable(attacker);
            enemy.distanceYd = bot->GetDistance(attacker);
            if (PlayerAttackerCounts(enemy, sPlayerbotAIConfig.sightDistance))
                onPlayers.push_back(attacker->GetGUID());
        }
    }
    // Nobody on a player: forget the last one, and ask nothing more.
    if (onPlayers.empty())
    {
        noticedPlayerAttacker.Clear();
        return;
    }

    TankWatchFacts watch;
    watch.tank = true;
    watch.stay = ai->HasStrategy("stay", BotState::BOT_STATE_NON_COMBAT) || ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT);
    watch.passive = ai->HasStrategy("passive", BotState::BOT_STATE_NON_COMBAT) ||
        ai->HasStrategy("passive", BotState::BOT_STATE_COMBAT) || ai->HasStrategy("passive", BotState::BOT_STATE_REACTION);
    watch.botLedRun = TortoiseBots::BotCommands::IsInServerLedDungeonRun(bot);
    if (!TankWatchesPlayers(watch) || !NewPlayerAttacker(onPlayers, noticedPlayerAttacker))
        return;

    context->GetValue<std::list<ObjectGuid>>("attackers")->Reset();
    context->GetValue<std::list<ObjectGuid>>("attackers", 1)->Reset();
    context->GetValue<bool>("has attackers")->Reset();
    context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Reset();
    context->GetValue<Unit*>("tank target")->Reset();
}

namespace
{
    // True while the held order on target is a fight in progress, not a
    // stale pointer. Victim or threat on the bot, its pet, or a live
    // groupmate counts, as does an explicit order the bot is still walking
    // to (in order range, bot moving). Everything else - far, idle,
    // unreachable, evading - is stale and must not veto combat end.
    bool CombatOrderEngaged(PlayerbotAI* ai, Player* bot, Unit* target, ObjectGuid const& attackGuid)
    {
        if (!target)
            return false;
        Creature* const creature = target->ToCreature();
        if (creature && creature->IsInEvadeMode())
            return false;
        if (ai->OrderedRogueTargetInReach(target))
            return true;
        if (creature && creature->CanNotReachTarget())
            return false;
        if (target->GetVictim() == bot)
            return true;
        if (target->GetThreatManager().GetThreat(bot) > 0.0f)
            return true;
        if (Pet* pet = bot->GetPet())
        {
            if (target->GetVictim() == pet || target->GetThreatManager().GetThreat(pet) > 0.0f)
                return true;
        }
        if (Group* group = bot->GetGroup())
        {
            Group::MemberSlotList const& slots = group->GetMemberSlots();
            for (Group::member_citerator itr = slots.begin(); itr != slots.end(); ++itr)
            {
                Player* member = ObjectAccessor::FindPlayer(itr->guid);
                if (!member || member == bot || !sServerFacade.IsAlive(member) || !member->IsInWorld() ||
                    member->GetMapId() != bot->GetMapId())
                    continue;
                if (target->GetVictim() == member || target->GetThreatManager().GetThreat(member) > 0.0f)
                    return true;
            }
        }
        // An explicit order still being walked to: the bot's own attack
        // target inside order range while the bot moves. A standing bot
        // holding a far order is wedged, not pulling.
        bool const botClosing = sServerFacade.isMoving(bot) || (bot && bot->isMoving());
        if (!attackGuid.IsEmpty() && target->GetGUID() == attackGuid &&
            bot->IsWithinDistInMap(target, sPlayerbotAIConfig.reactDistance) && botClosing)
            return true;
        // Someone else's fight the bot walked into: a target already in
        // core combat with a victim holds while the bot is still closing on
        // it. A standing bot beside a mob that is fighting a third party is
        // scenery - the mob's live victim kept the bot in the combat engine
        // with no victim of its own, the issue #1190 latch.
        if (WalkedIntoFight(botClosing, sServerFacade.IsInCombat(target),
                target->GetVictim() != nullptr,
                bot->IsWithinDistInMap(target, sPlayerbotAIConfig.sightDistance)))
            return true;
        return false;
    }

    // True when "attackers" names a fight that is not one of the bot's own
    // orders. AttackersValue counts the bot's attack, pull and explicit target
    // as an attacker while they resolve (InCombat's checkPullTargets), so a
    // raw "has attackers" veto held combat on the very order the idle exit
    // exists to clear. Those orders were judged by CombatOrderHolds already.
    bool HasForeignAttackers(PlayerbotAI* ai, ObjectGuid const& attackGuid,
        ObjectGuid const& explicitGuid, ObjectGuid const& pullGuid)
    {
        std::list<ObjectGuid> const& attackers =
            ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get();
        for (ObjectGuid const& guid : attackers)
        {
            if (guid == attackGuid || guid == explicitGuid || guid == pullGuid)
                continue;
            return true;
        }
        return false;
    }
}

bool CombatEndTrigger::IsActive()
{
    // Check if the bot is currently in combat
    if (ai->IsStateActive(BotState::BOT_STATE_COMBAT))
    {
        if (Unit* const opened = ai->PlayerPullTarget())
            if (AI_VALUE(Unit*, "tank target") == opened || (!ai->PlayerPullBossFight() && TankPlayerRescueTarget(ai)))
                return false;

        // Don't end combat if pull is in progress
        PullStrategy* strategy = PullStrategy::Get(ai);
        if (strategy && strategy->HasTarget())
            return false;

        // The Hakkar walk-out puller stays in combat while its task runs unshot (DungeonRunSeekWalkoutHoldCombat):
        // the walk-out is a combat-engine action, and on the non-combat engine `follow`, food or drink walked the
        // puller off its stand (walk 56). The hold ends with the task: the shot, the 25 s, an abort, death or charm.
        // It needs DungeonRunSeekWalkoutFocus, which keeps the held puller's other combat actions from running.
        if (ai::WalkoutHoldCombatOn(sPlayerbotAIConfig.dungeonRunSeekWalkoutHoldCombat,
                                    sPlayerbotAIConfig.dungeonRunSeekWalkoutFocus) &&
            ai::IsLiveWalkoutPuller(bot))
            return false;

        // A held order vetoes combat end only while it is a real fight. A
        // stale order on a far, idle, unreachable or evading mob must not:
        // the bot would sit in the combat engine doing nothing until the
        // 5-minute combat-stuck rescue, the way Grin did.
        Unit* currentTarget = AI_VALUE(Unit*, "current target");
        ObjectGuid attackGuid = AI_VALUE(ObjectGuid, "attack target");
        ObjectGuid explicitGuid = AI_VALUE(ObjectGuid, "explicit attack target");
        Unit* attackTarget = attackGuid.IsEmpty() ? nullptr : ai->GetUnit(attackGuid);
        bool orderHolds = CombatOrderHolds(
            currentTarget && sServerFacade.IsAlive(currentTarget) && sServerFacade.IsHostileTo(currentTarget, bot),
            currentTarget && CombatOrderEngaged(ai, bot, currentTarget, attackGuid)) ||
            CombatOrderHolds(
                attackTarget && sServerFacade.IsAlive(attackTarget) && sServerFacade.IsHostileTo(attackTarget, bot),
                attackTarget && CombatOrderEngaged(ai, bot, attackTarget, attackGuid));

        // The bot's own orders come back as "attackers" while they resolve,
        // so only the rest can veto: those are the fights of a groupmate,
        // the master, or a unit hitting the bot (see HasForeignAttackers).
        // The cheap list decides the common "no attackers at all" case; only
        // a non-empty list is walked to tell our own order from a real fight.
        Unit* pullTarget = AI_VALUE(Unit*, "pull target");
        ObjectGuid pullGuid = pullTarget ? pullTarget->GetGUID() : ObjectGuid();
        bool const hasForeignAttackers = AI_VALUE(bool, "has attackers") &&
            HasForeignAttackers(ai, attackGuid, explicitGuid, pullGuid);

        // Core quiet, no foreign fight, no engaged order: clear whatever
        // stale orders survive and switch at once when the idle window has
        // passed, the way .combatstop does. The normal path keeps its instant
        // switch when no order is held at all.
        // Only an order on a live unit waits out the idle window: it may still
        // turn into a fight. A killed or vanished target is a finished order;
        // counting it kept every fight shorter than the window in the combat
        // engine, standing idle by the corpse, until the window ran out.
        Unit* explicitTarget = explicitGuid.IsEmpty() ? nullptr : ai->GetUnit(explicitGuid);
        bool const anyOrder = currentTarget || attackTarget || !attackGuid.IsEmpty() || !explicitGuid.IsEmpty();
        bool const staleOrder = (currentTarget && sServerFacade.IsAlive(currentTarget)) ||
            (attackTarget && sServerFacade.IsAlive(attackTarget)) ||
            (explicitTarget && sServerFacade.IsAlive(explicitTarget));
        time_t const combatStart = AI_VALUE(time_t, "combat start time");
        uint32 const idleSeconds = combatStart ? uint32(time(0) - combatStart) : 0;
        if (!CombatEndDue(hasForeignAttackers, orderHolds, staleOrder,
                sServerFacade.IsInCombat(bot), idleSeconds))
            return false;
        if (TortoiseBots::aoe::PlayerLedDungeon(bot))
            for (Player* member : LiveGroupMembers(bot->GetGroup()))
            {
                if (!member->IsAlive() || !member->IsInMap(bot) || bot->GetExactDist(member) > 40.0f)
                    continue;
                for (Unit* attacker : member->getAttackers())
                    if (attacker && attacker->IsAlive() && attacker->GetVictim() == member &&
                        !sServerFacade.IsFriendlyTo(bot, attacker) && !PossibleTriggersValue::IsHazardOnly(attacker) &&
                        attacker->IsInMap(member) && (!attacker->IsCreature() || !attacker->ToCreature()->IsInEvadeMode()))
                        return false;
            }
        if (anyOrder)
        {
            AiObjectContext* context = ai->GetAiObjectContext();
            context->GetValue<ObjectGuid>("attack target")->Set(ObjectGuid());
            context->GetValue<ObjectGuid>("explicit attack target")->Set(ObjectGuid());
            context->GetValue<Unit*>("current target")->Set(nullptr);
            bot->AttackStop();
        }

        return true;
    }

    return false;
}

bool DeathTrigger::IsActive()
{
    return !ai->IsStateActive(BotState::BOT_STATE_DEAD) && !sServerFacade.IsAlive(bot);
}

bool ResurrectTrigger::IsActive()
{
    return ai->IsStateActive(BotState::BOT_STATE_DEAD) && sServerFacade.IsAlive(bot);
}
