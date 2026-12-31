
#include "playerbot/playerbot.h"
#include "playerbot/GuildOrderSources.h"
#include "GrindTargetValue.h"
#include <optional>
#include "playerbot/GroupMembers.h"
#include "RtiTargetValue.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/RandomBotFacade.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/WorldPosition.h"
#include "AttackersValue.h"
#include "PossibleAttackTargetsValue.h"
#include "playerbot/strategy/actions/ChooseTargetActions.h"
#include "playerbot/strategy/values/FreeMoveValues.h"
#include "playerbot/policy/pull/PullRegenPolicy.h"
#include "host/TbCreatureRank.h"
#include "host/TbGridHelpers.h"
#include "host/TbHostShareMobs.h"
#include "host/TbHostGuildOrderFarm.h"
#include "host/TbIgnore.h"
#include "playerbot/policy/travel/PointDangerPolicy.h"
#include "playerbot/policy/world/FreeGrindPolicy.h"
#include "playerbot/policy/world/RareHuntPolicy.h"
#include "playerbot/GrindSpotPolicy.h"
#include "runtime/GuildOrderSourcesPolicy.h"
#include "../../../../runtime/AltBotService.h"
#include "../../../../runtime/AltBotPolicy.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "CellImpl.h"

namespace
{
// Highest level above the bot a grind target may have. A character below level 10 has
// weapon skill 5 and no abilities, so of the orders it placed on a mob two or more levels
// above it about 1% ended in a kill (0.3% for melee) against 16-28% at the bot's own
// level - and those orders were 15% of all grind orders in a measured level-1 pool. Only
// the solo grind is restricted: a bot following a real player is told what to fight, and
// the battleground exemption stays where it always was, on the check itself.
// The numbers live in PullRegenPolicy.h (PullGrindLevelCap) next to the
// pull-regen gate so the cap stays testable on its own.
int MaxGrindLevelOverBot(Player* bot, PlayerbotAI* ai)
{
    return ai::PullGrindLevelCap(bot->GetLevel(), ai->HasRealPlayerMaster());
}

// Does killing this creature lower a reputation (the core's ReputationOnKill rows)?
bool KillLowersReputation(uint32 entry)
{
    ReputationOnKillEntry const* rep = sObjectMgr->GetReputationOnKilEntry(entry);
    return rep && (rep->RepValue1 < 0 || rep->RepValue2 < 0);
}

// W1 (review): the facts of a candidate as far as a free bot's choice to START a fight goes, read from the unit once (FreeGrindPolicy.h
// holds the rule itself). Self-defence is not this question: the attackers loop of FindTargetForGrinding answers what already fights the
// bot or its group before the possible targets are read.
TortoiseBots::world::FreeGrindFacts FreeGrindFactsOf(Unit* unit, Player* bot)
{
    TortoiseBots::world::FreeGrindFacts facts;
    facts.player = unit->IsPlayer();
    facts.friendly = sServerFacade.IsFriendlyTo(bot, unit);
    facts.playerControlled = !facts.player && unit->GetCharmerOrOwnerPlayerOrPlayerItself() != nullptr;
    if (!facts.player)
    {
        facts.serviceNpc = unit->HasNpcFlag(UNIT_NPC_FLAG_QUESTGIVER) ||
            unit->HasNpcFlag(UNIT_NPC_FLAG_VENDOR) ||
            unit->HasNpcFlag(UNIT_NPC_FLAG_TRAINER) ||
            unit->HasNpcFlag(UNIT_NPC_FLAG_FLIGHTMASTER) ||
            unit->HasNpcFlag(UNIT_NPC_FLAG_INNKEEPER);
    }
    if (Creature* creature = dynamic_cast<Creature*>(unit))
    {
        CreatureTemplate const* info = creature->GetCreatureTemplate();
        facts.guard = info && (info->flags_extra & CREATURE_FLAG_EXTRA_GUARD) != 0;
        facts.civilian = info && (info->flags_extra & CREATURE_FLAG_EXTRA_CIVILIAN) != 0;
        facts.killLowersReputation = KillLowersReputation(creature->GetEntry());
        facts.tappedByAnotherPlayer = creature->hasLootRecipient() && !creature->isTappedBy(bot);
        // The same deny list the destination gate reads (#1074): an entry on it is never a fight a free bot starts.
        // Rank is deliberately not part of this fact: ShouldHuntRare below sends a free bot after a rare on purpose.
        // Self-defence is a different path and still answers first.
        facts.deniedPrey = ai::GrindPreyDenied(creature->GetEntry());
    }
    return facts;
}

// The refusal of the free rule in words for the grind log, empty when there is none.
std::string FreeGrindRefusalReason(TortoiseBots::world::FreeGrindFacts const& facts)
{
    return TortoiseBots::world::FreeGrindRefusalText(TortoiseBots::world::FreeGrindRefusalOf(facts));
}
}

bool GrindTargetValue::IsAllowedInstanceTarget(PlayerbotAI* ai, Unit* target)
{
    if (!target) return false;
    Player* bot = ai->GetBot();
    Group* group = bot->GetGroup();
    Player* master = ai->GetMaster();
    if (!group || !ai->HasRealPlayerMaster() || !master || master->GetGroup() != group ||
        !bot->IsInWorld() || !bot->GetMap()->IsDungeon())
        return true;

    AiObjectContext* context = ai->GetAiObjectContext();
    if (AI_VALUE(ObjectGuid, "explicit attack target") == target->GetGUID()) return true;
    int const mark = RtiTargetValue::GetRtiIndex(AI_VALUE(std::string, "rti"));
    if (mark >= 0 && ObjectGuid(group->GetTargetIcon(mark)) == target->GetGUID()) return true;

    // A global combat flag can belong to another party. Require this group's
    // actual victim/threat relationship, never a stale autonomous attack order.
    if (!target->IsInCombat() || !target->IsInMap(bot)) return false;
    for (Player* member : LiveGroupMembers(group))
    {
        if (!member->IsInWorld() || !member->IsAlive() || !member->IsInMap(bot)) continue;
        auto engaged = [target](Unit* unit)
        {
            return unit && (target->GetVictim() == unit || unit->GetVictim() == target ||
                target->GetThreatManager().GetThreat(unit) > 0.0f);
        };
        if (engaged(member) || engaged(member->GetPet())) return true;
    }
    return false;
}

Unit* GrindTargetValue::Calculate()
{
    uint32 memberCount = 1;
    Group* group = bot->GetGroup();
    if (group)
        memberCount = group->GetMembersCount();

    Unit* target = NULL;
    uint32 assistCount = 0;
    while (!target && assistCount < memberCount)
    {
        target = FindTargetForGrinding(assistCount++);
    }

    // Idle-starter fallback: the normal scan found nothing and the bot holds
    // no travel destination, so without this it idles until a mob wanders
    // into the 60 yd scan. A low-level masterless bot then walks to the
    // nearest in-cap XP mob instead of gossip-touring the camp. An order leg
    // picks the bot's fights (craft waiting and recovering are order states
    // too), and this fallback is another way to start one.
    if (!target && !ai::GuildOrderLegOwnsBot(bot))
        target = FindIdleFallbackTarget();

    return target;
}

Unit* GrindTargetValue::FindOrderPrey()
{
    if (!tbhost::guild_order_farm::OrderPreyHuntActive(bot))
        return nullptr;

    // A skin or drop order parked on its spot hunts the order's own
    // creatures, not whichever skinnable mob wandered in: the spot's spawns
    // may stand outside the normal 60 yd candidate scan, and a neutral beast
    // (a boar) never pulls the bot itself. The attack still goes through the
    // ordinary combat rules; only the pick is steered.
    std::list<Unit*> units;
    TortoiseBots::units::VisitUnfriendlyUnits(bot, TortoiseBots::GuildOrders::kOrderDropHuntYd, units);

    Unit* best = nullptr;
    float bestDist = 0.0f;
    for (Unit* unit : units)
    {
        if (!unit || !sServerFacade.IsAlive(unit) || !IsAllowedInstanceTarget(ai, unit))
            continue;

        Creature* creature = dynamic_cast<Creature*>(unit);
        if (!creature || (!ai::GuildOrderSkinMobFor(bot, creature->GetEntry()) &&
            !ai::GuildOrderDropMobFor(bot, creature->GetEntry())))
            continue;
        if (creature->CanNotReachTarget() || creature->IsInEvadeMode())
            continue;
        // The order's own kill window (bot + 2) already passed in
        // GuildOrderDropMobFor; the grind's pull cap is stricter below level
        // 10 (+1), so the hunt never starts a fight the grind would refuse.
        if (!ai::PullLevelWithinCap((int)unit->GetLevel(), bot->GetLevel(), ai->HasRealPlayerMaster()))
            continue;
        if (!AttackersValue::IsValid(unit, bot, nullptr, false, false))
            continue;
        if (creature->hasLootRecipient() && !creature->isTappedBy(bot))
            continue;
        if (!PossibleAttackTargetsValue::IsPossibleTarget(unit, bot,
                TortoiseBots::GuildOrders::kOrderDropHuntYd, false))
            continue;
        // Same free-bot rule as any other pull: a kill that moves a standing
        // or a service NPC stays refused. A neutral creature is allowed.
        if (sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster())
        {
            auto const facts = FreeGrindFactsOf(unit, bot);
            if (!TortoiseBots::world::FreeBotMayStartFight(facts))
                continue;
        }

        float const dist = sServerFacade.GetDistance2d(bot, unit);
        if (best && dist >= bestDist)
            continue;
        // An order drop or skin mob can stand inside an elite camp: the
        // source fits the bot's level (GuildOrderDropMobFor), the camp does
        // not. The order leg works alone even when the bot carries a distant
        // group id, so the camp rule is the solo one: a masterless bot from
        // level 4 refuses a kill with a hostile elite in the 40 yd danger
        // band. Round 23: Wolffury, level 59, died nine times in the
        // Hinterlands treant camp of level 60-62 elites.
        if (!ai->HasRealPlayerMaster() && bot->GetLevel() >= 4)
        {
            WorldPosition mobPos(unit);
            uint32 const highestEliteNear = mobPos.GetHighestHostileEliteLevelNear(
                ai::POINT_DANGER_RADIUS_YD, bot->GetTeam());
            if (highestEliteNear != 0 && ai::EliteCampDangerous(true, (int)highestEliteNear, bot->GetLevel()))
                continue;
        }
        best = unit;
        bestDist = dist;
    }
    return best;
}

Unit* GrindTargetValue::FindTargetForGrinding(int assistCount)
{
    Group* group = bot->GetGroup();

    // TEMP-DEBUG(grind-target): the existing "debug grind" strategy only reaches a
    // real player master via TellPlayer, which silently no-ops for random bots (no
    // master to tell) - mirror the same verdict to a file so masterless random bots
    // are traceable too, tagging the reaction (hostile/neutral/friendly) to see if
    // neutral starting-zone wildlife is being systematically skipped. Remove once
    // the "bots not picking fights" investigation concludes.
    auto logGrind = [&](Unit* u, const std::string& reason)
    {
        if (ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
            ai->TellPlayer(GetMaster(), chat->formatWorldobject(u) + " " + reason);

        if (sPlayerbotAIConfig.hasLog("grind_target.csv"))
        {
            std::ostringstream out;
            out << sPlayerbotAIConfig.GetTimestampStr() << "+00,";
            out << bot->GetName() << ",\"" << u->GetName() << "\"," << u->GetEntry() << ",";
            out << (int)sServerFacade.IsHostileTo(bot, u) << "," << (int)sServerFacade.IsFriendlyTo(bot, u) << ",";
            out << bot->GetDistance(u) << ",\"" << reason << "\"";
            sPlayerbotAIConfig.log("grind_target.csv", out.str().c_str());
        }
    };

    int const maxLevelOver = MaxGrindLevelOverBot(bot, ai);

    // A mob an active quest asks for is skipped by the level cap while the
    // bot is below level 10 without a real player master: a level-2 bot on a
    // quest trip still cannot kill a level-5+ mob, and ordering it only
    // produces the corpse the destination gate above now refuses to walk to
    // (62% of level 1-4 pool deaths were by mobs 2+ levels above). From level
    // 10, or with a real player master, quest work keeps the old exemption.
    bool const questWorkCapped = bot->GetLevel() < 10 && !ai->HasRealPlayerMaster();
    auto levelTooHigh = [&](Unit* unit)
    {
        if (bot->InBattleground() || unit->GetGUID().IsPlayer() ||
            (int)unit->GetLevel() - (int)bot->GetLevel() <= maxLevelOver)
            return false;

        if (questWorkCapped)
            return true;

        return !AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry()));
    };

    // Self-defence first: the unit that holds the bot as victim, or that damaged
    // it inside ai::AttackerAnswerWindowMs, is the pick whatever the travel,
    // recovery, level, leash, evade and unreachable rules say. The damage hook
    // remembers a hit the core has already dropped from the attacker scan, and
    // the action's revenge block needs the pick to be non-null to run at all.
    // Players are left to the enemy-player kit, as every grind path does.
    if (Unit* attacker = ai->SelfDefenceTarget())
    {
        if (!attacker->IsPlayer() && IsAllowedInstanceTarget(ai, attacker))
        {
            logGrind(attacker, "(hostile) selected (self-defence).");
            return attacker;
        }
    }

    std::list<ObjectGuid> attackers = context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get();
    for (std::list<ObjectGuid>::iterator i = attackers.begin(); i != attackers.end(); i++)
    {
        Unit* unit = ai->GetUnit(*i);
        if (!unit || !sServerFacade.IsAlive(unit) || !IsAllowedInstanceTarget(ai, unit))
            continue;

        // Belt and braces: "possible attack targets" is built from "attackers", which
        // already refuses an evading creature, but this loop trusts a cached list and
        // returns on the first hit - so the one predicate that decides whether the mob
        // can be hurt at all is applied here as well, with a reason in the grind log.
        // The core flags a creature it cannot path to long before it walks home:
        // m_TargetNotReachableTimer > 3 s (IsEvadeBecauseTargetNotReachable) while the
        // full evade reset takes 24 s. An order placed in that window never lands.
        // Self-defence: an attacker that just hit the bot keeps the order even while
        // the core has it flagged; the reach action decides how far to chase, and it
        // refuses to follow an evading one home on purpose. New pulls keep both flags.
        bool const selfDefence = ai->WasRecentlyDamagedBy(unit);
        if (!selfDefence && unit->IsCreature() && static_cast<Creature*>(unit)->CanNotReachTarget())
        {
            logGrind(unit, "(hostile) ignored (unreachable).");
            continue;
        }
        if (!selfDefence && unit->IsCreature() && static_cast<Creature*>(unit)->IsInEvadeMode())
        {
            logGrind(unit, "(hostile) ignored (evading).");
            continue;
        }

        // Solo bots (no master at all) are bounded by scan radius only; any
        // follower keeps the free-move leash so grind never picks a target the
        // follow strategy would immediately pull it back from.
        if (!bot->InBattleground() && ai->GetMaster() && !CanFreeMoveValue::CanFreeTarget(ai, GuidPosition(unit)))
        {
            logGrind(unit, "(hostile) ignored (out of free range).");
            continue;
        }

        // Self-defence has no level cap (donor mod-playerbots
        // GrindTargetValue::FindTargetForGrinding returns the first live
        // attacker unconditionally): a mob already fighting the bot must be
        // answered however far above it stands. The +1 grind cap stays on
        // NEW pulls in the possible-targets loop below (levelTooHigh there
        // is untouched); evade/unreachable and follower-leash guards above
        // stay. Without this the pick comes back null on a taker corridor,
        // AttackAnythingAction::isUseful bails before its revenge block, and
        // the bot walks through +2 mobs without a swing (Renees hand-ins:
        // 3/83 fought back vs 48% on grind trips, Oct 2026 pool).
        logGrind(unit, "(hostile) selected.");
        return unit;
    }

    // Self-defence above answers anything already fighting the bot. A craft
    // order's next step (a reagent mail, the walk to it, the cast) only runs
    // out of combat, so the bot opens no new fight while it waits. An order
    // bot healing from a death is in the same bind: the camp that killed it
    // is where it stands, and a new pull there cost it the next revive too.
    if (ai::GuildOrderCraftWaiting(bot) || ai::GuildOrderRecovering(bot))
        return nullptr;

    // A skin or drop farm order parked on its spot hunts the order's own
    // creatures before the zone's ordinary mobs: that is the work it was sent
    // to do.
    if (Unit* orderPrey = FindOrderPrey())
        return orderPrey;

    // An order leg owns the bot's time and walk: a fresh pull beside the road
    // held it at the camp it was fighting in, and the leg never moved (live: a
    // herb order spent its hour skinning bears in Ashenvale, never reaching
    // Darkshore). Self-defence and the order's own prey are answered above;
    // this only refuses a new, optional fight.
    if (ai::GuildOrderLegOwnsBot(bot))
        return nullptr;

    std::list<ObjectGuid> targets = *context->GetValue<std::list<ObjectGuid> >("possible targets");

    if (targets.empty())
        return NULL;

    float distance = 0;
    Unit* result = NULL;
    bool resultIsRare = false;

    bool travelTargetWorking = AI_VALUE(bool, "travel target working");
    bool travelTargetTraveling = AI_VALUE(bool, "travel target traveling");
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    bool isGrindTravelDest = travelTarget && typeid(travelTarget->GetDestination()) == typeid(GrindTravelDestination);

    struct MemberInfo {
        Player* player;
        float x, y;
    };
    std::vector<MemberInfo> groupMembers;
    if (group)
    {
        Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
        groupMembers.reserve(groupSlot.size());
        for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
        {
            Player* member = ObjectAccessor::FindPlayer(itr->guid);
            if (member && sServerFacade.IsAlive(member))
                groupMembers.push_back({ member, member->GetPositionX(), member->GetPositionY() });
        }
    }

    // A solo pool bot with nobody to share a pull with: the pack rule below applies to it alone.
    bool const soloPool = !group && sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster() && !bot->InBattleground();
    bool const checkCamp = !group && !ai->HasRealPlayerMaster() && !bot->GetMap()->Instanceable();
    bool const checkMeleeApproach = checkCamp && soloPool && !ai->IsRanged(bot);
    int bestHelpers = 2;

    std::unordered_map<uint32, bool> needForQuestCache;
    std::unordered_map<uint32, bool> orderPreyCache;

    // Read once per scan, and only if a candidate gets this far: the value walks the whole target list itself.
    std::optional<Unit*> dangerousElite;
    for (std::list<ObjectGuid>::iterator tIter = targets.begin(); tIter != targets.end(); tIter++)
    {
        Unit* unit = ai->GetUnit(*tIter);
        if (!unit || !IsAllowedInstanceTarget(ai, unit))
            continue;


        if (abs(bot->GetPositionZ() - unit->GetPositionZ()) > sPlayerbotAIConfig.spellDistance)
        {
            logGrind(unit, "ignored (to far above/below).");
            continue;
        }

        // As above: solo bots skip, followers keep the leash. The old "far from
        // master" block is gone: it was unreachable (the master local was nulled
        // for real players, which never have an AI), and CanFreeTarget already
        // bounds followers to free-move range around the follow target.
        if (!bot->InBattleground() && ai->GetMaster() && !CanFreeMoveValue::CanFreeTarget(ai, GuidPosition(unit))) //Do not grind mobs far away from master.
        {
            logGrind(unit, "ignored (out of free range).");
            continue;
        }

        if (levelTooHigh(unit))
        {
            logGrind(unit, std::to_string((int)unit->GetLevel() - (int)bot->GetLevel()) + " levels above bot).");
            continue;
        }

        // The Forever deny list is not a free-bot rule (#1074): no bot STARTS a fight with these spawns on its own, whatever its
        // master. A quest that needs the kill is the exception - the bot must be able to fight what it was sent for - and
        // self-defence is the attackers loop above, an explicit attack order another action.
        if (ai::GrindPreyDenied(unit->GetEntry()) &&
            !AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry())))
        {
            logGrind(unit, "ignored (dangerous prey).");
            continue;
        }

        // W1 (review): a free bot starts only the fights the world allows it to start - an ordinary hostile or neutral NPC, not a
        // player, a player-controlled unit, a quest giver, vendor, trainer, flight master, innkeeper, guard or civilian, not a kill
        // that lowers a standing, not a friendly unit and not a mob another player tapped. Self-defence is the attackers loop above,
        // which has already answered anything fighting the bot or its group. ForeverCore only: on Turtle `IsFreeBot` is also every pool
        // random bot, whose pick stays as it was (the compat pair answers false there).
        if (sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster())
        {
            auto facts = FreeGrindFactsOf(unit, bot);
            // The quest exception above holds here too: a kill an active quest needs is fair prey for a free bot.
            if (facts.deniedPrey && AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry())))
                facts.deniedPrey = false;
            if (!TortoiseBots::world::FreeBotMayStartFight(facts))
            {
                logGrind(unit, "ignored (free bot: " + FreeGrindRefusalReason(facts) + ").");
                continue;
            }
        }

        // #24: a pool bot leaves the camp to the real player working it - no new pull on a mob he stands next to, nor on one his
        // open quests need while it is near him. Self-defence is the attackers loop above (already returned for anything fighting
        // the bot or its group); the rule never reaches it. ForeverCore only (the Turtle pair answers false).
        if (tbhost::sharemobs::Judge(bot, unit) != TortoiseBots::world::MobVerdict::None)
        {
            logGrind(unit, "ignored (a real player works this area).");
            continue;
        }

        // No player pull while either side is fresh from a revive: pool bots of
        // both factions revived at one shared spirit healer and killed each
        // other in a loop. Self-defence (the attackers loop above) still fights.
        if (Player* victim = unit->ToPlayer())
        {
            PlayerbotAI* victimAi = PlayerbotAIStorage::Instance().GetAI(victim);
            if (ai->InReviveGrace() || (victimAi && victimAi->InReviveGrace()) ||
                victim->HasAura(SPELL_ID_PASSIVE_RESURRECTION_SICKNESS))
            {
                logGrind(unit, "ignored (revive grace).");
                continue;
            }
        }

        Creature* creature = dynamic_cast<Creature*>(unit);
        uint32 const rank = (creature && creature->GetCreatureTemplate()) ? TortoiseBots::creature::RankOf(creature) : 0;
        bool const canFightElite = AI_VALUE(bool, "can fight elite");
        bool const isRareHunt = creature && TortoiseBots::world::ShouldHuntRare(
            sPlayerbotAIConfig.huntRares, sRandomBotFacade.IsFreeBot(bot), ai->HasRealPlayerMaster(),
            bot->InBattleground(), rank, canFightElite, bot->GetLevel(), unit->GetLevel(), maxLevelOver);
        if (creature && creature->GetCreatureTemplate() && rank > TortoiseBots::creature::RankNormal && !canFightElite && !isRareHunt)
        {
            logGrind(unit, "ignored (can not fight elites currently).");
            continue;
        }

        if (!AttackersValue::IsValid(unit, bot, nullptr, false, false))
        {
            logGrind(unit, "ignored (is pet or evading/unkillable).");
            continue;
        }
        // Issue #872: an autonomous alt never PICKS a target whose kill
        // lowers a reputation on its own. Self-defence (the attackers loop
        // above) still answers anything that attacks it, and rep lost in a
        // group fight is accepted. The core's ReputationOnKill table says
        // whose kill moves which standing and by how much.
        if (TortoiseBots::AltBotService::Instance().IsAutonomous(bot->GetGUID()) &&
            unit->IsCreature())
        {
            Creature const* creature = static_cast<Creature const*>(unit);
            bool killLowersRep = KillLowersReputation(creature->GetEntry());
            if (!TortoiseBots::AltBotMayPickTarget(killLowersRep))
            {
                logGrind(unit, "ignored (kill lowers reputation).");
                continue;
            }
        }

        if (!PossibleAttackTargetsValue::IsPossibleTarget(unit, bot, sPlayerbotAIConfig.sightDistance, false))
        {
            logGrind(unit, "ignored (tapped, cced or out of range).");
            continue;
        }
        // `.tb ignore`: a listed mob is never a new pull (nor a hostile pick above: the list never reaches "possible attack targets") -
        // unless it is attacking the bot or any party member (it attacks -> the bots defend).
        if (TortoiseBots::i13::IsIgnored(bot, unit->GetGUID()) &&
            !PossibleAttackTargetsValue::IgnoredMobAttacksParty(unit, bot))
        {
            logGrind(unit, "ignored (on the commander's ignore list).");
            continue;
        }

        // Wild XP-granting type-8 beasts (Deer/Cow) are fair game, not critter
        // skips: gate the skip on the grey-level/no-XP verdict. Pre-attack
        // MaNGOS::XP::Gain is 0 for any creature nobody has damaged yet.
        if (creature && creature->GetCreatureType() == CREATURE_TYPE_CRITTER && !bot->isHonorOrXPTarget(unit) && urand(0, 10))
        {
            logGrind(unit, "ignored (ignore critters).");
            continue;
        }

        float newdistance = sServerFacade.GetDistance2d(bot, unit);

        uint32 entry = unit->GetEntry();
        bool needForQuest = false;
        if (entry)
        {
            auto cacheIt = needForQuestCache.find(entry);
            if (cacheIt != needForQuestCache.end())
            {
                needForQuest = cacheIt->second;
            }
            else
            {
                needForQuest = AI_VALUE2(bool, "need for quest", std::to_string(entry));
                needForQuestCache[entry] = needForQuest;
            }
        }

        // The guild order's own prey (a creature whose skin or body loot the
        // order farms) is the reason the bot stands in this zone: it is never
        // skipped like an unneeded mob and is picked before the other mobs.
        if (entry)
        {
            auto preyIt = orderPreyCache.find(entry);
            if (preyIt == orderPreyCache.end())
                preyIt = orderPreyCache.emplace(entry,
                    GuildOrderSkinMobFor(bot, entry) || GuildOrderDropMobFor(bot, entry)).first;
            if (preyIt->second)
            {
                needForQuest = true;
                newdistance = std::max(0.0f, newdistance - 30.0f);
            }
        }

        if (entry && !needForQuest)
        {
            // Was < 99 (99% skip chance for anything not tied to an active quest
            // objective) - with grind_target.csv logging live, this was confirmed as
            // the dominant reason bots weren't engaging: 23,863 "no grind target
            // found" against only 664 successful selections in one run, and the
            // rejected candidates were overwhelmingly real, appropriate-level,
            // killable mobs (Rat, Ragged Young Wolf, Duskbat, Defias Cutpurse, etc.),
            // not grey/no-XP ones - bots were holding out for quest-specific kills
            // almost exclusively instead of grinding on anything nearby. Lowered so
            // bots still lean toward quest-relevant kills when traveling somewhere
            // specific, but no longer skip everything else 99% of the time.
            if (!isRareHunt && urand(0, 100) < 20 && travelTargetWorking && !isGrindTravelDest)
            {
                logGrind(unit, "ignored (not needed for active quest).");
                continue;
            }
            // A grey (no-XP) creature is never worth starting a fight over (issue
            // #396): an autonomous pool bot skips it outright, mirroring the donor
            // mod-playerbots hard gate (!bot->isHonorOrXPTarget). Self-defence still
            // applies (the attackers loop above returns before this), quest-objective
            // kills stay allowed (needForQuest branch), and bots with a real-player
            // master keep the old probabilistic lean so explicit orders are unchanged.
            else if (creature && !bot->isHonorOrXPTarget(unit))
            {
                if (!ai->HasRealPlayerMaster() && !bot->InBattleground())
                {
                    logGrind(unit, "ignored (grey, no xp).");
                    continue;
                }
                if (urand(0, 50))
                {
                    logGrind(unit, "ignored (not xp and not needed for quest).");
                    continue;
                }
            }
            else if (urand(0, 100) < 75)
            {
                logGrind(unit, "increased distance (not needed for quest).");
                newdistance += 20;
            }
        }

        if (!bot->InBattleground() && GetTargetingPlayerCount(unit) > assistCount)
        {
            logGrind(unit, std::to_string(GetTargetingPlayerCount(unit)) + " bots already targeting).");
            newdistance += GetTargetingPlayerCount(unit) * 5;
        }

        float const approachRadius = checkMeleeApproach && !needForQuest &&
            (int)unit->GetLevel() > (int)bot->GetLevel() - ai::PACK_SAFE_LEVELS_BELOW ? ai::PACK_RADIUS_YD : 0.0f;
        auto const helpers = checkCamp && creature ? TortoiseBots::units::GrindCampHelpers(creature, bot, targets,
            bestHelpers, [this](ObjectGuid const& guid) { return ai->GetUnit(guid); }, approachRadius)
            : std::optional<int>{0};
        if (!helpers) continue;
        // Elite camps: same data-only gate as the idle fallback below — a
        // mob standing next to a same-band-or-above elite is skipped for a
        // solo masterless pool bot before it becomes the best candidate
        // (the elite social-aggros into the "fair" fight). Candidate-gated
        // like the fallback (only a mob nearer than the current best pays
        // the index query); groups and real-player-mastered bots keep
        // today's behaviour. Self-defence (the attackers loop above) still
        // answers anything already fighting the bot.
        if ((!result || *helpers < bestHelpers || newdistance < distance) &&
            ai::EliteCampDangerApplies(sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster(),
                ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr, bot->GetLevel()))
        {
            WorldPosition mobPos(unit);
            uint32 const highestEliteNear = mobPos.GetHighestHostileEliteLevelNear(
                ai::POINT_DANGER_RADIUS_YD, bot->GetTeam());
            if (highestEliteNear != 0 && ai::EliteCampDangerous(true, (int)highestEliteNear, bot->GetLevel()))
            {
                logGrind(unit, "ignored (elite camp).");
                continue;
            }
        }

        if (!dangerousElite)
            dangerousElite = AI_VALUE(Unit*, "dangerous elite");
        if (Unit* elite = *dangerousElite)
        {
            if (elite != unit && unit->IsWithinDist(elite, ai::ROAMING_ELITE_AVOID_YD))
            {
                logGrind(unit, "ignored (roaming elite near).");
                continue;
            }
        }

        if (soloPool && (!result || *helpers < bestHelpers || (isRareHunt && !resultIsRare) || newdistance < distance))
        {
            int idleNear = 0;
            for (ObjectGuid const& otherGuid : targets)
            {
                if (otherGuid == *tIter)
                    continue;
                Unit* other = ai->GetUnit(otherGuid);
                if (other && other->IsCreature() && sServerFacade.IsAlive(other) && !other->IsInCombat() &&
                    other->IsHostileTo(bot) && unit->IsWithinDist(other, ai::PACK_RADIUS_YD))
                    ++idleNear;
            }
            ai::PackVerdict const pack = ai::PackPullVerdict(idleNear, (int)unit->GetLevel(), bot->GetLevel(), needForQuest);
            if (pack == ai::PackVerdict::Skip)
            {
                logGrind(unit, "ignored (pack of " + std::to_string(idleNear + 1) + ").");
                continue;
            }
            if (pack == ai::PackVerdict::Penalize)
                newdistance += ai::PACK_NEIGHBOUR_PENALTY_YD;
        }

        if (group)
        {
            Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
            for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
            {
                Player* member = ObjectAccessor::FindPlayer(itr->guid);
                if (!member || !sServerFacade.IsAlive(member))
                    continue;

                newdistance = sServerFacade.GetDistance2d(member, unit);
                if (!result || (isRareHunt && !resultIsRare) || (isRareHunt == resultIsRare && newdistance < distance))
                {
                    distance = newdistance;
                    result = unit;
                    resultIsRare = isRareHunt;
                }
            }
        }
        else
        {
            if (!result || *helpers < bestHelpers || (isRareHunt && !resultIsRare) ||
                (isRareHunt == resultIsRare && newdistance < distance && urand(0, abs(distance - newdistance)) > sPlayerbotAIConfig.sightDistance * 0.1))
            {
                bestHelpers = *helpers;
                distance = newdistance;
                result = unit;
                resultIsRare = isRareHunt;
            }
        }
    }

    // One pathfind per pick, on the winner only: a candidate across a mine shaft or
    // cliff walls the bot (bot spends 24 s attacking air, the core evades the mob).
    if (result && result->IsCreature())
    {
        Creature* picked = static_cast<Creature*>(result);
        if (picked->CanNotReachTarget() ||
            !WorldPosition(bot).canPathTo(WorldPosition(result), bot))
        {
            logGrind(result, "ignored (no path).");
            result = NULL;
        }
    }
    if (result)
    {
        logGrind(result, "selected.");
    }
    else if (sPlayerbotAIConfig.hasLog("grind_target.csv"))
    {
        std::ostringstream out;
        out << sPlayerbotAIConfig.GetTimestampStr() << "+00,";
        out << bot->GetName() << ",\"none\",0,0,0,0,\"no grind target found\"";
        sPlayerbotAIConfig.log("grind_target.csv", out.str().c_str());
    }
    if (!result && ai->HasStrategy("debug grind", BotState::BOT_STATE_NON_COMBAT))
    {
        ai->TellPlayer(GetMaster(), "No grind target found.");
    }

    return result;
}

Unit* GrindTargetValue::FindIdleFallbackTarget()
{
    // Gate first, scan never: the wider grid visit only runs for an idle
    // bot with no journey and an empty normal pick (see
    // GrindIdleFallbackAllowed in GrindSpotPolicy.h). Everything else keeps
    // today's behaviour. Called only when the normal pick came back empty,
    // so normalPickEmpty is true by construction.
    TravelTarget* travelTarget = AI_VALUE(TravelTarget*, "travel target");
    if (!ai::GrindIdleFallbackAllowed(sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster(),
        bot->GetLevel(), travelTarget && travelTarget->IsActive(),
        sServerFacade.IsInCombat(bot), bot->InBattleground(),
        WorldPosition(bot).isOverworld(), AI_VALUE(bool, "can move around"), true))
        return nullptr;

    uint32 const nowMs = WorldTimer::getMSTime();
    if (lastIdleFallbackMs && nowMs - lastIdleFallbackMs < ai::GRIND_IDLE_FALLBACK_INTERVAL_MS)
        return nullptr;
    lastIdleFallbackMs = nowMs;
    // The normal 60 yd scan is empty by construction here: look a little
    // wider for the nearest mob the bot can actually fight. Every per-mob
    // gate mirrors the normal pick - in-cap only (PullGrindLevelCap, never
    // loosened), XP-paying only (no greys), attackable, unclaimed - plus a
    // path check per candidate so the order never becomes the 50 yd stare
    // the reach action then has to give up on.
    std::list<Unit*> units;
    float const campRadius = std::max(ai::PACK_RADIUS_YD,
        sWorld->getFloatConfig(CONFIG_CREATURE_FAMILY_ASSISTANCE_RADIUS));
    TortoiseBots::units::VisitUnfriendlyUnits(bot, ai::GRIND_IDLE_FALLBACK_RANGE_YD + campRadius, units);

    bool const soloPool = !bot->GetGroup();
    int const maxLevelOver = MaxGrindLevelOverBot(bot, ai);
    Unit* best = nullptr;
    float bestDist = 0.0f;
    int bestHelpers = 2;

    // Read once per scan, and only if a candidate gets this far: the value walks the whole target list itself.
    std::optional<Unit*> dangerousElite;
    for (Unit* unit : units)
    {
        if (!unit || !sServerFacade.IsAlive(unit) || !IsAllowedInstanceTarget(ai, unit))
            continue;

        Creature* creature = dynamic_cast<Creature*>(unit);
        if (!creature)
            continue;

        if (creature->CanNotReachTarget())
            continue;
        if (creature->IsInEvadeMode())
            continue;

        if ((int)unit->GetLevel() - (int)bot->GetLevel() > maxLevelOver)
            continue;

        if (creature->GetCreatureTemplate() && TortoiseBots::creature::RankOf(creature) > TortoiseBots::creature::RankNormal &&
            !AI_VALUE(bool, "can fight elite"))
            continue;

        if (!AttackersValue::IsValid(unit, bot, nullptr, false, false))
            continue;

        // The deny list is not a free-bot rule here either (#1074), and a quest kill stays fair prey: the wider fallback scan
        // is still a fight the bot starts.
        if (ai::GrindPreyDenied(unit->GetEntry()) &&
            !AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry())))
            continue;

        // W1 (review): the same rule as the normal pick - the fallback is another way to START a fight - and the same gate (ForeverCore
        // only; the Turtle pick is unchanged). A quest's own kill keeps its exception (#1074).
        if (sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster())
        {
            auto facts = FreeGrindFactsOf(unit, bot);
            if (facts.deniedPrey && AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry())))
                facts.deniedPrey = false;
            if (!TortoiseBots::world::FreeBotMayStartFight(facts))
                continue;
        }

        // #24: a mob next to a real player, or one his open quests need while it is near him, is no fallback target either.
        if (tbhost::sharemobs::Judge(bot, unit) != TortoiseBots::world::MobVerdict::None)
            continue;

        if (!PossibleAttackTargetsValue::IsPossibleTarget(unit, bot, ai::GRIND_IDLE_FALLBACK_RANGE_YD, false))
            continue;

        // Grey (no-XP) creatures are never worth starting a fight over, and
        // critters only when they pay XP (issue #396). Revenge still applies
        // through the attackers loop, which runs before this.
        if (!bot->isHonorOrXPTarget(unit))
            continue;

        bool const needForQuest = soloPool && AI_VALUE2(bool, "need for quest", std::to_string(unit->GetEntry()));
        float const approachRadius = soloPool && !ai->IsRanged(bot) && !needForQuest &&
            (int)unit->GetLevel() > (int)bot->GetLevel() - ai::PACK_SAFE_LEVELS_BELOW ? ai::PACK_RADIUS_YD : 0.0f;
        float dist = sServerFacade.GetDistance2d(bot, unit);
        auto const helpers = !bot->GetGroup() && !bot->GetMap()->Instanceable() ? TortoiseBots::units::GrindCampHelpers(
            creature, bot, units, bestHelpers, [](Unit* unit) { return unit; }, approachRadius) : std::optional<int>{0};
        if (helpers && soloPool)
        {
            int idleNear = 0;
            for (Unit* other : units)
                if (other && other != unit && other->IsCreature() && sServerFacade.IsAlive(other) && !other->IsInCombat() &&
                    other->IsHostileTo(bot) && unit->IsWithinDist(other, ai::PACK_RADIUS_YD))
                    ++idleNear;
            auto const pack = ai::PackPullVerdict(idleNear, (int)unit->GetLevel(), bot->GetLevel(), needForQuest);
            if (pack == ai::PackVerdict::Skip) continue;
            if (pack == ai::PackVerdict::Penalize)
                dist += ai::PACK_NEIGHBOUR_PENALTY_YD;
        }
        if (!helpers || (best && *helpers == bestHelpers && !(dist < bestDist)))
            continue;

        // Above the starter band the fallback walks into real camps, so the
        // travel layer's own survival gates apply: no mob inside a camp the
        // bot keeps dying in (issue #398), and no mob whose surroundings
        // hold hostiles past the grind cap (PointDangerPolicy.h, #418).
        // Both are data-only reads (avoidance list, static spawn index),
        // run only for a candidate nearer than the current best.
        WorldPosition mobPos(unit);
        if (ai->IsDeathSpotAvoided(mobPos.GetMapId(), mobPos.getX(), mobPos.getY(), nowMs))
            continue;
        uint32 const highestNear = mobPos.GetHighestHostileLevelNear(
            ai::POINT_DANGER_RADIUS_YD, bot->GetTeam());
        if (highestNear != 0 && ai::PointDangerous((int)highestNear, bot->GetLevel()))
            continue;
        // Elite camps: skip a mob camped next to a same-band-or-above
        // rank-1 elite for a solo masterless pool bot (fair-fight losses).
        // Groups and real-player-mastered bots keep today's behaviour.
        if (ai::EliteCampDangerApplies(sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster(),
            ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr, bot->GetLevel()))
        {
            uint32 const highestEliteNear = mobPos.GetHighestHostileEliteLevelNear(
                ai::POINT_DANGER_RADIUS_YD, bot->GetTeam());
            if (highestEliteNear != 0 && ai::EliteCampDangerous(true, (int)highestEliteNear, bot->GetLevel()))
                continue;
        }
        if (!dangerousElite)
            dangerousElite = AI_VALUE(Unit*, "dangerous elite");
        if (Unit* elite = *dangerousElite)
        {
            if (elite != unit && unit->IsWithinDist(elite, ai::ROAMING_ELITE_AVOID_YD))
                continue;
        }

        if (!WorldPosition(bot).canPathTo(WorldPosition(unit), bot))
            continue;

        best = unit;
        bestDist = dist;
        bestHelpers = *helpers;
    }

    return best;
}

int GrindTargetValue::GetTargetingPlayerCount( Unit* unit )
{
    Group* group = bot->GetGroup();
    if (!group)
        return 0;

    int count = 0;
    Group::MemberSlotList const& groupSlot = group->GetMemberSlots();
    for (Group::member_citerator itr = groupSlot.begin(); itr != groupSlot.end(); itr++)
    {
        Player *member = ObjectAccessor::FindPlayer(itr->guid);
        if( !member || !sServerFacade.IsAlive(member) || member == bot)
            continue;

        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(member);
        if ((ai && *ai->GetAiObjectContext()->GetValue<Unit*>("current target") == unit) ||
            (!ai && member->GetTarget() == unit->GetGUID()))
            count++;
    }

    return count;
}

Unit* DangerousEliteValue::Calculate()
{
    if (!ai::EliteCampDangerApplies(sRandomBotFacade.IsFreeBot(bot) && !ai->HasRealPlayerMaster(),
        ai->HasRealPlayerMaster(), bot->GetGroup() != nullptr, bot->GetLevel()))
        return nullptr;

    Unit* closest = nullptr;
    float closestDist = 0.0f;
    for (ObjectGuid const& guid : AI_VALUE(std::list<ObjectGuid>, "possible targets"))
    {
        Creature* creature = dynamic_cast<Creature*>(ai->GetUnit(guid));
        if (!creature || !creature->IsAlive() || !creature->GetCreatureTemplate())
            continue;
        uint32 const rank = TortoiseBots::creature::RankOf(creature);
        if (rank != TortoiseBots::creature::RankElite && rank != TortoiseBots::creature::RankRareElite && rank != TortoiseBots::creature::RankWorldBoss)
            continue;
        if (!ai::EliteCampDangerous(true, (int)creature->GetLevel(), bot->GetLevel()))
            continue;
        if (!sServerFacade.IsHostileTo(creature, bot))
            continue;
        float const dist = bot->GetDistance(creature);
        if (!closest || dist < closestDist)
        {
            closest = creature;
            closestDist = dist;
        }
    }
    return closest;
}
