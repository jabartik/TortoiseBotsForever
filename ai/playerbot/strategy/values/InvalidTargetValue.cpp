
#include "playerbot/playerbot.h"
#include "playerbot/FankrissGauntletPolicy.h"
#include "InvalidTargetValue.h"
#include "playerbot/BossTacticsStand.h"
#include "playerbot/strategy/actions/ViscidusActions.h"
#include "PossibleAttackTargetsValue.h"
#include "AttackersValue.h"
#include "EnemyPlayerValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "host/TbAoeKeepLanding.h"
#include "host/TbPartyCombat.h"

using namespace ai;

bool InvalidTargetValue::Calculate()
{
    Unit* target = AI_VALUE(Unit*, qualifier);
    if (!target || !target->IsInWorld() || target->GetMapId() != bot->GetMapId())
    {
        return true;
    }

    // Reject before explicit orders or the cached attacker fallback can retain it.
    if (IgnoreFankrissGauntlet(bot, target))
        return true;

    // AiPlayerbot.DungeonRunCharmYield: a group member a creature is charming is dropped from the current target
    // before the explicit-order exceptions below keep it (select new target clears it, as for a held entry).
    if (AttackersValue::CharmedAllyOffLimits(target, bot))
        return true;

    // A neutral or friendly quest giver is dropped only while the one rule blocks him: his victim is no group
    // member or pet, the player or a tank is not fighting him, and no order names him.
    if (AttackersValue::FriendlyQuestGiverBlocked(target, bot))
        return true;

    Unit* duelTarget = AI_VALUE(Unit*, "duel target");
    if (duelTarget && duelTarget == target)
    {
        return false;
    }

    // A creature in evade mode cannot be killed: the core refuses to start an attack on
    // one, and every point of damage aimed at it is dropped (WorldObject::DealDamageMods).
    // AttackersValue::IsValid already refuses such a creature when a new target is picked;
    // one already held has to be dropped here, or the bot keeps "fighting" it - silent,
    // motionless, and taking nothing - until the creature resets 24 s later.
    Creature* creature = dynamic_cast<Creature*>(target);
    if (creature && creature->IsInEvadeMode())
    {
        return true;
    }

    // The creature's path failure describes its own victim. An ordered rogue already in reach can still try it.
    if (creature && creature->CanNotReachTarget() &&
        (qualifier != "current target" || !ai->OrderedRogueTargetInReach(target)))
    {
        return true;
    }

    if (qualifier == "current target")
    {
        if (target->GetGUID() != bot->GetTarget())
        {
            return true;
        }
    }

    // Viscidus globs are deliberately passive and fail the ordinary attacker-validity
    // test until damaged. The encounter handoff may precede this bot's combat flag, so
    // keep a glob the opt-in encounter selected instead of losing it to the attackers cache.
    if (target->GetEntry() == 15667 && GetViscidusCombatTarget(ai) == target) return false;
    // The same glob picked by the boss tactics kill_first row (#538): GetViscidusCombatTarget is a stand-in in the
    // slice build (SliceLinkStubs.cpp), so without this the glob was dropped before a ranged bot's first cast landed
    // (Codex final review). Only that add, only while the encounter runs (PassiveKillFirstTarget).
    if (target->GetEntry() == 15667 && PassiveKillFirstTarget(ai, bot, target)) return false;

    // Immune to all damage (ImmuneTargetPolicy.h): dropped, also the tank's (its assist keeps a mob it does not
    // hold). A player's order keeps it.
    if (qualifier == "current target" && PossibleAttackTargetsValue::LeftAsImmune(target, bot))
        return true;

    // A player command deliberately selects a hostile target before either side
    // has threat.  The ordinary validity path requires active combat, which made
    // ranged bots immediately discard that target before their first spell (a
    // melee bot happened to survive because auto-attack creates combat at once).
    // Keep every normal attackability/range/CC check, but let the bot's own
    // explicit attack target pass the combat-only gate until the pull begins.
    const bool explicitAttackTarget = qualifier == "current target" &&
        AI_VALUE(ObjectGuid, "attack target") == target->GetGUID();

    // A crowd-controlled target is nobody's current target while another
    // uncontrolled enemy remains: a bot that took it before the CC landed (or
    // picked it up as a loose add) otherwise keeps swinging and breaks the
    // hold. The direct check avoids the cached target list's delay. A held CC
    // mark (under a CC cast bar or in its hold window) is dropped by the same
    // rule; a free mark (CC missed or broke) is a normal enemy and stays
    // valid. Exempt: the player's own attack/pull order, and a bot casting
    // crowd control at it (the cc order selects the mark; dropping it would
    // interrupt that very Polymorph). "rti cc" defaults to Moon on every bot,
    // so it cannot tell the CC owner apart.
    if (qualifier == "current target" && !explicitAttackTarget &&
        AI_VALUE(ObjectGuid, "explicit attack target") != target->GetGUID() &&
        !FindNonCcTargetStrategy::IsCastingCcAt(bot, target))
    {
        CcGuard ccGuard(ai);
        if (ccGuard.IsHeldCcMark(target))
            return true;
        if (FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target))
            return true;
    }
    // A hit can put a ward in combat without giving it the threat or victim the normal check expects.
    if (qualifier == "current target" && KillFirstSummonTarget(ai, bot, target))
        return false;

    // An explicit order carries the walk to the target: keep the same wider ceiling
    // here or the order is accepted and then discarded as invalid on the next tick.
    const bool validTarget = PossibleAttackTargetsValue::IsValid(target, bot,
        explicitAttackTarget ? sPlayerbotAIConfig.reactDistance : sPlayerbotAIConfig.sightDistance, false, !explicitAttackTarget);
    if (!validTarget)
    {
        std::list<ObjectGuid> attackers = AI_VALUE(std::list<ObjectGuid>, "possible attack targets");
        if (std::find(attackers.begin(), attackers.end(), target->GetGUID()) != attackers.end())
        {
            return false;
        }
        if (qualifier == "current target" && TortoiseBots::aoe::PlayerLedDungeon(bot) &&
            tbhost::LivePartyEnemy(bot, target) && CcGuard(ai).FightsGroup(target) &&
            !AttackersValue::IgnoreTarget(target, bot) &&
            PossibleAttackTargetsValue::IsValid(target, bot, sPlayerbotAIConfig.sightDistance, false, false))
            return false;
    }

    return !validTarget;
}
