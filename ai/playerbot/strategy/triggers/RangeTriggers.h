#pragma once
#include "playerbot/GroupMembers.h"
#include "playerbot/strategy/Trigger.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/HealReachPolicy.h"
#include "playerbot/WanderBandPolicy.h"
#include "playerbot/strategy/values/HealerCoverage.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/strategy/generic/CombatStrategy.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "playerbot/strategy/values/PossibleAttackTargetsValue.h"
#include "playerbot/strategy/values/Formations.h"
#include "playerbot/strategy/values/LastMovementValue.h"
#include "playerbot/FormationStationPolicy.h"
#include "playerbot/FollowDeadZonePolicy.h"
#include "playerbot/FollowShutDoorGlue.h"
#include "playerbot/MagmaHazardPolicy.h"
#include "playerbot/WorldPosition.h"
#include "host/ModuleLog.h"
#include "host/run/TbRunHooks.h"
#include "runtime/policy/class/HolyMeleeWeavePolicy.h"
#include "MoveSpline.h"
#include <ctime>
#include <tuple>

namespace ai
{
    // Defined in ReachTargetActions.cpp: what a formation slot is read against (the idle enemies of a run or a player's
    // party; the sight of one; the spots other members took), whether the player-led rule applies and the player's stand.
    void FormationIdlePacksRead(PlayerbotAI* ai, Player* bot, Unit* leader, std::vector<StandPullIdlePack>& out);
    bool FormationPlayerLedApplies(PlayerbotAI* ai, Player* bot);
    bool GroundFollowRetryDue(PlayerbotAI* ai, Player* bot, Unit* target);
    bool GroundFollowTrailDue(PlayerbotAI* ai, Player* bot, Unit* target);
    bool FormationPlayerStandDue(PlayerbotAI* ai, Player* bot, Unit* leader);
    Player* DungeonFollowGuardLeader(PlayerbotAI* ai, Player* bot, Unit* target);
    bool FormationPackSeen(Player* bot, float x, float y, float z, StandPullIdlePack const& pack);
    void FormationTakenSpotsRead(Player* bot, std::vector<FormationStationSpot>& out);
    void FormationEndSlotMove(Player* bot, Unit* leader, FormationStationMemory const& station);
    bool FormationWalkGuardOn(PlayerbotAI* ai, Player* bot);
    float LeaderFloorApartYd(PlayerbotAI* ai, Player* bot, Unit* leader);
    void NoteFollowPlace(Player* bot, Unit* leader, float x, float y, float z, char const* why);
    // Defined in ReachTargetActions.cpp: whether a walk to `spot` wakes an idle pack (the leash's own route scan).
    bool HealSightWalkWakes(PlayerbotAI* ai, Player* bot, WorldPosition const& spot,
        std::vector<G3D::Vector3> const* launched, bool followWalk);
}

namespace ai
{
    // dmn-r9c: defined in ReachTargetActions.cpp (the stand-pull leash glue).
    bool StandPullSafeDistanceWalkOffFor(PlayerbotAI* ai, Player* bot);

    class EnemyTooCloseForSpellTrigger : public Trigger
    {
    public:
        EnemyTooCloseForSpellTrigger(PlayerbotAI* ai) : Trigger(ai, "enemy too close for spell") {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            if (target)
            {
                if (ai->HasStrategy("follow", BotState::BOT_STATE_COMBAT) ||
                    ai->HasStrategy("guard", BotState::BOT_STATE_COMBAT) ||
                    ai->HasStrategy("wander", BotState::BOT_STATE_COMBAT))
                    if(bot->GetClass() != CLASS_HUNTER || sServerFacade.GetDistance2d(bot, target) > 5.0f)
                        return false;

                const bool canMove = !PossibleAttackTargetsValue::HasBreakableCC(target, bot) && !PossibleAttackTargetsValue::HasUnBreakableCC(target, bot);

                // Don't move if the target is targeting you and you can't add distance between you and the target
                if (target->GetVictim() == bot && canMove && target->GetSpeed(MOVE_RUN) > (bot->GetSpeed(MOVE_RUN) * 0.65))
                {
                    return false;
                }

                float const combatReach = bot->GetMeleeRange(target);
                float const minDistance = ai->GetRange("spell") + combatReach;
                float const targetDistance = sServerFacade.GetDistance2d(bot, target) + combatReach;

                // No need to move if the target is rooted and you can shoot
                if (!canMove && (targetDistance > minDistance))
                {
                    return false;
                }

                bool isBoss = false;
                bool isRaid = false;
                bool isVictim = target->GetVictim() && target->GetVictim()->GetGUID() == bot->GetGUID();

                if (target->IsCreature())
                {
                    Creature* creature = ai->GetCreature(target->GetGUID());
                    if (creature)
                    {
                        isBoss = creature->isWorldBoss();
                    }
                }

                if (bot->GetMap()->IsRaid())
                    isRaid = true;

                // Party keep-away: a tank-held mob standing on a caster never
                // fires the victim gate below, so the caster stands in melee.
                // When the mob is in melee reach of THIS bot and a live tank
                // groupmate exists to take it, step out anyway: Flee() runs
                // to the tank when one is near. Solo bots keep the slow-kite
                // guard above, never this row. Hunters keep their own gate.
                if (bot->GetClass() != CLASS_HUNTER && !isVictim && bot->GetGroup() &&
                    bot->IsWithinMeleeRange(target))
                {
                    // A weaving Holy paladin walked in on purpose: stay there
                    // while its own gate allows the weave (group healthy,
                    // engaged non-player target, not a raid). Healing, solo
                    // and raid cases fall through to the flee rules below.
                    if (sPlayerbotAIConfig.holyPaladinMeleeWeave && bot->GetClass() == CLASS_PALADIN && ai->IsHeal(bot))
                    {
                        TortoiseBots::HolyMeleeWeaveInput weave;
                        weave.enabled = true;
                        weave.isHolyPaladin = true;
                        weave.inGroup = bot->GetGroup()->GetMembersCount() >= 2;
                        weave.inRaid = isRaid;
                        weave.hasTarget = true;
                        weave.targetAlive = sServerFacade.IsAlive(target);
                        weave.targetIsPlayer = target->IsPlayer();
                        weave.targetEngaged = target->IsInCombat();
                        weave.selfHealthPct = AI_VALUE2(uint8, "health", "self target");
                        weave.partyMemberToHealPct = AI_VALUE2(uint8, "health", "party member to heal");
                        weave.mediumHealthPct = static_cast<uint8_t>(sPlayerbotAIConfig.mediumHealth);
                        if (TortoiseBots::HolyMeleeWeaveAllowed(weave))
                            return false;
                    }

                    // A party healer holds its ground here while a groupmate
                    // needs a real heal (below medium health): Flee() runs up
                    // to twice the flee range in the open world, out of heal
                    // range of the member it should be saving. Only this case:
                    // the mob is not on the healer (victim cases below still
                    // back off), raids keep the keep-away, and the healer's
                    // own low health still lets it go.
                    if (!isRaid && ai->IsHeal(bot) &&
                        AI_VALUE2(uint8, "health", "self target") >= sPlayerbotAIConfig.lowHealth &&
                        AI_VALUE2(uint8, "health", "party member to heal") < sPlayerbotAIConfig.mediumHealth)
                        return false;

                    for (Player* member : LiveGroupMembers(bot->GetGroup()))
                    {
                        if (member && member != bot && sServerFacade.IsAlive(member) &&
                            bot->GetMapId() == member->GetMapId() && ai->IsTank(member))
                            return true;
                    }
                }
                // Casters have no minimum range — only flee if the mob is actually targeting/attacking this bot.
                if (bot->GetClass() != CLASS_HUNTER && !isVictim && target->GetVictim() != bot)
                    return false;

                // Hunters have a dead zone (Auto Shot minimum range, melee reach
                // as fallback). While the pet, a tank or anyone else holds the
                // mob, step out only from inside it; beyond it the hunter can
                // shoot, so it stays and shoots. Donor mod-playerbots
                // (RangeTriggers.cpp) gates the same flee on melee range.
                // Inside the dead zone the hunter's own one-shot step-out row
                // ("hunter dead zone step out", HunterStrategy.cpp) owns the
                // move: this generic flee re-fired every tick there without
                // moving. Only a hunter without Auto Shot range data keeps the
                // melee-reach flee.
                if (bot->GetClass() == CLASS_HUNTER && !isVictim && target->GetVictim() != bot)
                {
                    float maxShotRange = 0.0f;
                    float minShotRange = 0.0f;
                    if (ai->GetSpellRange("auto shot", &maxShotRange, &minShotRange) && minShotRange > 0.0f)
                        return false;

                    return bot->IsWithinMeleeRange(target);
                }

                //if (isBoss || isRaid)
                //    return sServerFacade.IsDistanceLessThan(targetDistance, (ai->GetRange("spell") + combatReach) / 2);

                float coeff = 0.5f;
                if (target->IsPlayer())
                {
                    if (!isVictim)
                        coeff = 0.4f;
                    else
                        coeff = 0.6f;
                }
                else
                {
                    if (!isVictim)
                        coeff = 0.4f;
                    else
                        coeff = 0.6f;
                }

                if (isRaid)
                    coeff = 0.7f;

                return sServerFacade.IsDistanceLessOrEqualThan(targetDistance, minDistance * coeff);
            }
            return false;
        }
    };

    class EnemyTooCloseForShootTrigger : public Trigger
    {
    public:
        EnemyTooCloseForShootTrigger(PlayerbotAI* ai) : Trigger(ai, "enemy too close for shoot") {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            if (target)
            {
                // Don't move if the target is targeting you and you can't add distance between you and the target
                if (target->GetVictim() == bot && !target->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) && target->GetSpeed(MOVE_RUN) > (bot->GetSpeed(MOVE_RUN) * 0.65))
                {
                    return false;
                }

                float const combatReach = bot->GetMeleeRange(target);
                float const minShootDistance = ai->GetRange("shoot") + combatReach;
                float const targetDistance = sServerFacade.GetDistance2d(bot, target) + combatReach;

                // No need to move if the target is rooted and you can shoot
                if (target->m_movementInfo.HasMovementFlag(MOVEMENTFLAG_ROOT) && (targetDistance > minShootDistance))
                {
                    return false;
                }

                bool isBoss = false;
                bool isRaid = false;
                bool isVictim = target->GetVictim() && target->GetVictim()->GetGUID() == bot->GetGUID();

                if (target->IsCreature())
                {
                    Creature* creature = ai->GetCreature(target->GetGUID());
                    if (creature)
                    {
                        isBoss = creature->isWorldBoss();
                    }
                }

                if (bot->GetMap()->IsRaid())
                    isRaid = true;

                //if (isBoss || isRaid)
                //    return sServerFacade.IsDistanceLessThan(targetDistance, (ai->GetRange("spell") + combatReach));

                float coeff = 0.5f;
                if (target->IsPlayer())
                {
                    if (!isVictim)
                        coeff = 0.7f;
                    else
                        coeff = 1.0f;
                }
                else
                {
                    if (!isVictim)
                        coeff = 0.4f;
                    else
                        coeff = 0.6f;
                }

                if (isRaid)
                    coeff = 1.0f;

                return sServerFacade.IsDistanceLessOrEqualThan(targetDistance, minShootDistance * coeff);
            }

            return false;
        }
    };

    class EnemyTooCloseForMeleeTrigger : public Trigger
    {
    public:
        EnemyTooCloseForMeleeTrigger(PlayerbotAI* ai) : Trigger(ai, "enemy too close for melee", 3) {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            if (target && target->IsPlayer())
                return false;

            return target && AI_VALUE2(bool, "inside target", "current target");
        }
    };

    class EnemyInRangeTrigger : public Trigger
    {
    public:
        EnemyInRangeTrigger(PlayerbotAI* ai, std::string name, float distance, bool enemyMustBePlayer = false, bool enemyTargetsBot = false)
        : Trigger(ai, name)
        , distance(distance)
        , enemyMustBePlayer(enemyMustBePlayer)
        , enemyTargetsBot(enemyTargetsBot) {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            if (target)
            {
                if (enemyMustBePlayer && !target->IsPlayer())
                {
                    return false;
                }

                if (enemyTargetsBot && target->GetVictim() != bot)
                {
                    return false;
                }

                return sServerFacade.IsDistanceLessOrEqualThan(AI_VALUE2(float, "distance", "current target"), distance);
            }

            return false;
        }

    protected:
        float distance;
        bool enemyMustBePlayer;
        bool enemyTargetsBot;
    };

    class EnemyIsCloseTrigger : public EnemyInRangeTrigger
    {
    public:
        EnemyIsCloseTrigger(PlayerbotAI* ai) : EnemyInRangeTrigger(ai, "enemy is close", sPlayerbotAIConfig.tooCloseDistance) {}
    };

    class OutOfRangeTrigger : public Trigger
    {
    public:
        OutOfRangeTrigger(PlayerbotAI* ai, std::string name, float distance) : Trigger(ai, name)
        {
            this->distance = distance;
        }

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, GetTargetName());
            return target &&
                sServerFacade.IsDistanceGreaterThan(AI_VALUE2(float, "distance", GetTargetName()), distance);
        }

        virtual std::string GetTargetName() override { return "current target"; }

    protected:
        float distance;
    };

    class EnemyOutOfMeleeTrigger : public OutOfRangeTrigger
    {
    public:
        EnemyOutOfMeleeTrigger(PlayerbotAI* ai) : OutOfRangeTrigger(ai, "enemy out of melee range", sPlayerbotAIConfig.meleeDistance) {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, GetTargetName());
            if (!target)
                return false;

            return !bot->IsWithinMeleeRange(target) || !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
        }
    };

    class EnemyOutOfSpellRangeTrigger : public OutOfRangeTrigger
    {
    public:
        EnemyOutOfSpellRangeTrigger(PlayerbotAI* ai) : OutOfRangeTrigger(ai, "enemy out of spell range", ai->GetRange("spell")) {}

        virtual bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, GetTargetName());
            if (!target)
                return false;

            // "enemy" means enemy: a friendly current target (a wounded ally, a
            // stale target) must not drag a ranged bot across the zone.
            if (!sServerFacade.IsHostileTo(bot, target))
                return false;

            return target && (bot->GetDistance(target) > (distance - sPlayerbotAIConfig.contactDistance)) || !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
        }
    };

    class PartyMemberToHealOutOfSpellRangeTrigger : public OutOfRangeTrigger
    {
    public:
        PartyMemberToHealOutOfSpellRangeTrigger(PlayerbotAI* ai) : OutOfRangeTrigger(ai, "party member to heal out of spell range", ai->GetRange("heal")) {}
        virtual std::string GetTargetName() override { return "party member to heal"; }

        virtual bool IsActive() override
        {
            Unit* target = HealSightTarget(ai, bot);
            if (!target)
                return false;

            // The value names a tank even at full health. Out of combat that
            // pulled the healer to the tank instead of following its leader
            // (HealReachPolicy.h): only a member who needs a heal counts there.
            if (!HealReachWanted(ai->IsStateActive(BotState::BOT_STATE_COMBAT), target->GetHealthPct(),
                    float(sPlayerbotAIConfig.almostFullHealth)))
                return false;

            bool const outOfRange = (bot->GetDistance(target) > (distance - sPlayerbotAIConfig.contactDistance)) ||
                !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS);
            if (!outOfRange)
                return false;

            // In combat another healer with the ally in heal range covers it
            // (issue #904): the walk is the one that killed healers. Looked up
            // only when the ally really is out of reach.
            bool const inCombat = ai->IsStateActive(BotState::BOT_STATE_COMBAT);
            return HealReachWanted(inCombat, target->GetHealthPct(), float(sPlayerbotAIConfig.almostFullHealth),
                inCombat && AnotherHealerCoversAlly(ai, target, HealReachLimit(ai)));
        }
    };

    class FarFromMasterTrigger : public Trigger
    {
    public:
        FarFromMasterTrigger(PlayerbotAI* ai, std::string name = "far from master", float distance = 12.0f, int checkInterval = 50) : Trigger(ai, name, checkInterval), distance(distance) {}

        virtual bool IsActive() override
        {
            Unit* master = AI_VALUE(Unit*, "master target");
            if (master && sServerFacade.IsFriendlyTo(bot, master))
            {
                if (master->GetTransport() && master->GetTransport() == bot->GetTransport())
                    return false;

                return sServerFacade.IsDistanceGreaterThan(AI_VALUE2(float, "distance", "master target"), distance);
            }

            return false;
        }

    private:
        float distance;
    };

    class OutOfReactRangeTrigger : public FarFromMasterTrigger
    {
    public:
        OutOfReactRangeTrigger(PlayerbotAI* ai, std::string name = "out of react range", float distance = sPlayerbotAIConfig.reactDistance, int checkInterval = 2) : FarFromMasterTrigger(ai, name, distance, checkInterval) {}
    };

    class NotNearMasterTrigger : public OutOfReactRangeTrigger
    {
    public:
        NotNearMasterTrigger(PlayerbotAI* ai, std::string name = "not near master", int checkInterval = 2) : OutOfReactRangeTrigger(ai, name, ai::kFollowDeadZoneYd, checkInterval) {}

        virtual bool IsActive() override
        {
            return FarFromMasterTrigger::IsActive() && !sServerFacade.IsDistanceGreaterThan(AI_VALUE2(float, "distance", "master target"), sPlayerbotAIConfig.reactDistance);
        }
    };

    class UpdateFollowTrigger : public NotNearMasterTrigger
    {
        bool PlayerMovedOn()
        {
            auto const& stand = AI_VALUE(LastMovement&, "last movement").formationStand;
            Unit* const player = stand.placed ? AI_VALUE(Unit*, "follow target") : nullptr;
            return player && ai->IsSafe(player) &&
                FormationStationDistance(stand.x, stand.y, player->GetPositionX(), player->GetPositionY()) >
                    kFormationStationEnterYd;
        }

    public:
        UpdateFollowTrigger(PlayerbotAI* ai) : NotNearMasterTrigger(ai, "update follow", 3) {}

        bool needCheck() override
        {
            // The idle formation check runs every three seconds; ground rescue can retry sooner.
            return NotNearMasterTrigger::needCheck() || PlayerMovedOn() ||
                ai::GroundFollowTrailDue(ai, bot, AI_VALUE(Unit*, "follow target")) ||
                ai::GroundFollowCatchUpNeeded(ai, bot, AI_VALUE(Unit*, "follow target")) ||
                ai::GroundFollowRetryDue(ai, bot, AI_VALUE(Unit*, "follow target"));
        }

        virtual bool IsActive() override
        {
            if (ai->OwnerShoreReady())
                return true;
            if (ai->IsFollowDrinkHold())
                return false;

            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (PlayerMovedOn() || ai::GroundFollowTrailDue(ai, bot, followTarget) ||
                ai::GroundFollowCatchUpNeeded(ai, bot, followTarget) ||
                ai::GroundFollowRetryDue(ai, bot, followTarget))
                return true;
            if (TortoiseBots::run::BotRunSwimFollowDue(bot, followTarget) || ai->GetPlayerSwimTrail(followTarget, true))
                return true;

            if (!NotNearMasterTrigger::IsActive() || !followTarget || !ai->IsSafe(followTarget))
                return false;

            //We need to land or liftoff.
            if (followTarget->IsFlying() != bot->IsFlying() || followTarget->IsInFlight())
                return true;

            Formation* formation = AI_VALUE(Formation*, "formation");

            // The one shared follow dead zone: with a formation slot known, the
            // slot is the goal; the leader distance only opens the gate for a
            // slot that can stand outside it (a wide formation or a dungeon).
            if (formation)
            {
                LastMovement const& lastMove = AI_VALUE(LastMovement&, "last movement");
                FormationStationMemory const& station = lastMove.formationStation;
                if (FormationStationOwns(station, formation->GetSerial()))
                    return false;
                bool const hasSlot = station.formation == formation->GetSerial() &&
                    station.slotMap == bot->GetMapId() &&
                    // a refused slot with no spot in its place (yet) is none
                    (station.slotRead == FormationSlotRead::Clear || station.slotRead == FormationSlotRead::Replaced) &&
                    (station.settled || station.walking || station.slotFresh);
                float const masterDistance = AI_VALUE2(float, "distance", "master target");
                float const slotDistance = hasSlot
                    ? FormationStationDistance(bot->GetPositionX(), bot->GetPositionY(), station.slotX, station.slotY)
                    : 0.0f;
                if (FollowInPlace(masterDistance, slotDistance, hasSlot, ai->GetRange("follow")))
                    return false;
            }

            //Already using proper formation.
            if (bot->GetMotionMaster()->GetCurrentMovementGeneratorType() == FOLLOW_MOTION_TYPE &&
                sServerFacade.GetChaseTarget(bot) &&
                sServerFacade.GetChaseTarget(bot)->GetGUID() == followTarget->GetGUID())
                return false;

            if (!ai->IsStateActive(BotState::BOT_STATE_COMBAT))
                return true;

            Unit* target = AI_VALUE(Unit*, "current target");

            if (!target)
                return true;

            if (target->GetVictim() == bot) //Try pulling target to follow position
                return true;

            if (!ai->IsRanged(bot)) //Melee bots stay in melee.
                return false;

            WorldPosition formationPosition = AI_VALUE(WorldPosition, "formation position");

            if (formationPosition.sqDistance2d(target) > ai->GetRange("spell")) //Do not move to follow if we can't attack from that position.
                return false;

            return true;
        }

    };

    // Formation slot-keeping, idle or moving. The follow generator parks a
    // follower inside its own dead zone (the combat reaches plus the asked
    // range, about 4.5 yd), so a bot left to the core follow stands out of
    // formation and the shape disappears as soon as the party walks. This
    // fires while the bot stands more than kFormationStationExitYd off its
    // slot (the formation's location, which moves with the leader's facing)
    // and "formation station" then walks it there; the follow action yields
    // while that walk owns the bot. FormationStationPolicy.h owns the
    // hysteresis (walk past 1.5 yd, settle inside 1 yd, re-aim a moving slot
    // on a throttle, stay put around a still leader) and the per-bot memory
    // lives in the last movement value, so this trigger, the walk and the
    // follow action read one state.
    class FormationStationTrigger : public Trigger
    {
    public:
        FormationStationTrigger(PlayerbotAI* ai) : Trigger(ai, "formation station", 1) {}

        virtual bool IsActive() override
        {
            LastMovement& lastMove = AI_VALUE(LastMovement&, "last movement");
            FormationStationMemory& memory = lastMove.formationStation;
            // This tick's verdict only: a stale walk is never replayed.
            memory.slotFresh = false;
            memory.wantWalk = false;
            if (lastMove.directFollowerSplineId && !bot->movespline->Finalized() &&
                bot->movespline->GetId() == lastMove.directFollowerSplineId)
                return false;

            if (ai->IsStateActive(BotState::BOT_STATE_COMBAT))
            {
                memory.walking = false;
                return false;
            }
            Unit* followTarget = AI_VALUE(Unit*, "follow target");
            if (ai::GroundFollowTrailDue(ai, bot, followTarget) ||
                (lastMove.groundFollowStall.rescuing && DungeonFormationLeader(ai, bot, followTarget) &&
                    ai::GroundFollowCatchUpNeeded(ai, bot, followTarget)))
                return false;
            auto const* wetTrail = ai->GetPlayerSwimTrail(followTarget, true);
            if (!followTarget || !ai->IsSafe(followTarget) || wetTrail)
            {
                if (wetTrail && memory.walking && wetTrail->swimSpline != bot->movespline->GetId())
                    FormationEndSlotMove(bot, followTarget, memory);
                memory.walking = false;
                return false;
            }
            // A mounted pair keeps the follow action's wider mounted spacing,
            // and a flying or taxi leader is the follow action's own case: a
            // ground slot walk would ride into the follower's mount or drag it
            // down.
            if (bot->IsMounted() || followTarget->IsMounted() ||
                bot->IsFlying() || followTarget->IsFlying() || followTarget->IsInFlight())
            {
                memory.walking = false;
                memory.slotRead = FormationSlotRead::Clear;
                return false;
            }
            // The follow action owns a dead target's corpse walk; a shape round
            // a corpse is not a formation.
            if (!followTarget->IsAlive())
            {
                memory.walking = false;
                return false;
            }
            Formation* formation = AI_VALUE(Formation*, "formation");
            if (!formation)
            {
                memory.walking = false;
                return false;
            }

            // A real player has just come to a stand: his party's places are judged against the sleeping packs now.
            if (FormationPlayerStandDue(ai, bot, followTarget))
                memory.settled = false;

            float const botX = bot->GetPositionX();
            float const botY = bot->GetPositionY();
            float const botZ = bot->GetPositionZ();
            float const leaderX = followTarget->GetPositionX();
            float const leaderY = followTarget->GetPositionY();
            float const leaderZ = followTarget->GetPositionZ();
            bool const checkedStation = RunFormationStationApplies(bot, followTarget);
            Player* const floorLeader = DungeonFormationLeader(ai, bot, followTarget);
            Player* const standLeader = floorLeader && lastMove.formationStand.stands ?
                DungeonFollowGuardLeader(ai, bot, followTarget) : nullptr;
            if (standLeader && bot->GetExactDist(standLeader) > 10.0f)
            {
                memory.walking = memory.settled = false;
                return false;
            }
            if (standLeader && lastMove.formationStand.placed)
                return false;
            std::uint32_t doorRevision = 0;
            bool const doorNearby = PlayerDungeonHasShutDoor(ai, bot, &doorRevision, floorLeader);
            if (memory.doorRevision != doorRevision)
            {
                memory.doorRevision = doorRevision;
                memory.settled = false;
                memory.gaveUp = false;
            }
            if (!checkedStation)
            {
                memory.checkedSlot.reset();
                memory.sightWait.reset();
            }
            std::uint32_t const nowMs = WorldTimer::getMSTime();
            FormationStationLeader const leader{leaderX, leaderY, leaderZ, bot->GetMapId(), bot->GetInstanceId(),
                followTarget->GetGUID().GetCounter()};
            FormationStationShutDoors const shutDoors = checkedStation
                ? RunFormationStationShutDoors(bot) : FormationStationShutDoors{};
            FormationStationLeader const floorGuide = floorLeader ? FormationStationLeader{floorLeader->GetPositionX(),
                floorLeader->GetPositionY(), floorLeader->GetPositionZ(), leader.map, leader.instance,
                floorLeader->GetGUID().GetCounter(), doorRevision, {}, ai->GetTransitionGeneration()} : leader;
            if (floorLeader && memory.floorChecks.leader && std::fabs(botZ - memory.floorChecks.fromZ) > 1.0f)
                memory.ResetFloorChecks();
            bool const checkCurrent = checkedStation && memory.formation == formation->GetSerial() &&
                FormationStationCheckCurrent(memory.checkedSlot, leader, shutDoors, nowMs);

            // The common case after a walk: the bot stands on its slot beside a
            // leader that has neither moved nor turned past the station's
            // facing threshold, so this tick needs no formation location (a
            // vmap floor search), no navmesh probe and no tick. A slot the
            // station gave up on stays quiet whatever the follow action does
            // with the bot, until the leader moves or turns far enough.
            bool const leaderStillSinceSettle =
                FormationStationLeaderStill(memory, leaderX, leaderY, followTarget->GetOrientation());
            bool const botStillSinceSettle =
                FormationStationDistance(botX, botY, memory.settleBotX, memory.settleBotY) <=
                    kFormationStationExitYd;
            // #1319: straight above or below the player is not his place.
            float const apartYd = ai::LeaderFloorApartYd(ai, bot, followTarget);
            bool const proveAtFeet = floorLeader && (!FormationStationSameFloor(floorGuide.z, botZ) ||
                FormationFollowNeedsFloorProof(floorGuide.x, floorGuide.y, floorGuide.z, botX, botY, botZ));
            if (!standLeader && memory.formation == formation->GetSerial() && memory.settled && !memory.walking &&
                memory.slotRead != FormationSlotRead::Waiting && // a read still out goes on
                memory.slotRead != FormationSlotRead::NoSpot && // a slot passed over while he walked is looked at again
                (!checkedStation || (checkCurrent && FormationStationSameFloor(leaderZ, memory.slotZ))) &&
                (!floorLeader || !memory.floorChecks.leader || memory.floorChecks.LeaderCurrent(floorGuide)) &&
                (!proveAtFeet || (memory.floorChecks.feet && memory.floorChecks.feet->reaches &&
                    LeaderFloorStraightYd(memory.floorChecks.feet->end, {botX, botY, botZ}) <= 0.1f)) &&
                leaderStillSinceSettle && !(apartYd > 0.0f) && (memory.gaveUp || botStillSinceSettle))
                return false;

            // #1319: the slot failed from another floor: the walk goes to the player's own point.
            if (leaderStillSinceSettle && FormationStationWalksToLeader(memory, formation->GetSerial(), apartYd,
                    sServerFacade.isMoving(bot), WorldTimer::getMSTime()))
            {
                WorldPosition spot(followTarget);
                if (doorNearby && PlayerDungeonFollowSpot(ai, bot, spot, false) != FormationSlotRead::Clear)
                    return false;
                memory.slotX = leaderX;
                memory.slotY = leaderY;
                memory.slotZ = followTarget->GetPositionZ();
                memory.slotMap = bot->GetMapId();
                if (floorLeader)
                    memory.floorSlot = {memory.slotX, memory.slotY, memory.slotZ};
                memory.slotFresh = true;
                memory.wantWalk = true;
                ai::NoteFollowPlace(bot, followTarget, memory.slotX, memory.slotY, memory.slotZ, "walk-to-player");
                return true;
            }

            WorldPosition loc = formation->GetLocation();
            if (Formation::IsNullLocation(loc) || loc.mapId == -1 || bot->GetMapId() != loc.mapId)
            {
                if (!checkedStation)
                {
                    memory.walking = false;
                    return false;
                }
                loc = WorldPosition(followTarget);
            }
            FormationSlotRead const before = memory.slotRead;
            // The station owns the bot only near its slot: the slot can stand
            // well out from the leader (the outer column of a five-wide line at
            // the dungeon follow range is 8 yd out), so the reach follows the
            // slot instead of a flat distance from the leader.
            if (!standLeader && !FormationStationInReach(sServerFacade.GetDistance2d(bot, followTarget),
                    FormationStationDistance(loc.x, loc.y, leaderX, leaderY)))
            {
                memory.walking = false;
                memory.sightWait.reset();
                // #1265: a far follower walks its ordinary way; no spot is looked for, and a slot an enemy wakes at is not
                // followed.
                if (memory.formation != formation->GetSerial())
                {
                    memory = FormationStationMemory();
                    memory.formation = formation->GetSerial();
                }
                std::vector<StandPullIdlePack> idle;
                FormationIdlePacksRead(ai, bot, followTarget, idle);
                memory.slotRead = ai::FormationWalkGuardOn(ai, bot) ? FormationSlotRead::Clear
                    : FormationStationMovingRead(loc.x, loc.y, loc.z, idle.data(), idle.size(),
                        [&](StandPullIdlePack const& pack, float px, float py, float pz) {
                            return FormationPackSeen(bot, px, py, pz, pack);
                        });
                if (checkedStation && !FormationStationSameFloor(leaderZ, loc.z))
                    memory.slotRead = FormationSlotRead::NoSpot;
                if (FormationStationDropsSlot(before, memory.slotRead))
                    FormationEndSlotMove(bot, followTarget, memory);
                return false;
            }
            // #1265: a slot an idle enemy would wake at is refused (a server-led dungeon run and a real player's party:
            // nothing is read elsewhere).
            std::vector<StandPullIdlePack> idle;
            if (!checkCurrent)
                FormationIdlePacksRead(ai, bot, followTarget, idle);
            std::vector<StandPullIdlePack> nearby;
            if (standLeader)
                CollisionIdlePacksRead(ai, bot, nearby);
            auto const pointAllowed = [&](float px, float py, float pz) {
                return !standLeader || !DungeonFollowPointRefused(standLeader, {bot->GetMapId(), px, py, pz}, true, nearby);
            };
            bool const correcting = !pointAllowed(botX, botY, botZ);
            bool refusedLanding = false;
            if (standLeader && memory.aimAccepted && !bot->movespline->Finalized())
            {
                auto const& end = bot->movespline->FinalDestination();
                refusedLanding = !pointAllowed(end.x, end.y, end.z);
            }
            std::vector<FormationStationSpot> taken;
            if (!checkCurrent && (!idle.empty() || checkedStation))
                FormationTakenSpotsRead(bot, taken);
            bool const playerLed = !nearby.empty() || (!idle.empty() && ai::FormationPlayerLedApplies(ai, bot));
            auto const readSlot = [&](float& x, float& y, float& z, bool leaderStands) {
                auto const sees = [&](StandPullIdlePack const& pack, float px, float py, float pz) {
                    return FormationPackSeen(bot, px, py, pz, pack); // sight from the point judged
                };
                if (checkedStation)
                {
                    auto const read = FormationStationCheckedSlot(memory, leader, shutDoors, nowMs, x, y, z,
                        [&](auto const& walkClear) {
                            return FormationStationSafeSlot(x, y, z, leaderX, leaderY, leaderZ, idle.data(), idle.size(),
                                taken.data(), taken.size(), memory.sight, nowMs, sees, walkClear);
                        },
                        [&](float px, float py, float pz, unsigned int& searchesLeft) {
                            return RunFormationStationRouteClear(bot, lastMove, leaderZ, px, py, pz, searchesLeft);
                        });
                    if (!checkCurrent && !memory.gaveUp &&
                        (before == FormationSlotRead::Replaced || read == FormationSlotRead::Replaced) &&
                        FormationStationDistance(x, y, memory.slotX, memory.slotY) > kFormationStationExitYd)
                        memory.settled = false;
                    return read;
                }
                if (floorLeader)
                    memory.floorChecks.Refresh(floorGuide, {x, y, z}, botZ);
                auto const allowedSpot = [&](float px, float py, float pz) {
                    return pointAllowed(px, py, pz) && (!floorLeader || !memory.floorChecks.Refused({px, py, pz}));
                };
                if (correcting)
                    std::tie(x, y, z) = std::tie(botX, botY, botZ);
                bool const allowed = allowedSpot(x, y, z);
                if (allowed && ai::FormationWalkGuardOn(ai, bot))
                    return FormationSlotRead::Clear;
                if (!leaderStands && !standLeader)
                    return allowed ? FormationStationMovingRead(x, y, z, idle.data(), idle.size(), sees)
                                   : FormationSlotRead::NoSpot;
                FormationSlotRead const read = FormationStationSafeSlot(x, y, z, leaderX, leaderY, leaderZ,
                    idle.data(), idle.size(), taken.data(), taken.size(), memory.sight, nowMs, sees, allowedSpot);
                if (read != FormationSlotRead::NoSpot || !playerLed)
                    return read;
                auto const pathClear = [&](float& px, float& py, float& pz) {
                    float fx = px, fy = py, fz = pz;
                    if (!FinalizeFollowSpot(bot, bot->GetMap(), leaderX, leaderY, leaderZ, fx, fy, fz))
                        return false;
                    if (!allowedSpot(fx, fy, fz) || ExitRefusesSpot(bot, bot->GetMap(), fx, fy, fz))
                        return false;
                    if (HealSightWalkWakes(ai, bot, WorldPosition(bot->GetMapId(), fx, fy, fz), nullptr, true))
                        return false;
                    px = fx;
                    py = fy;
                    pz = fz;
                    return true;
                };
                if (FormationStationBackSpot(leaderX, leaderY, leaderZ, memory.stableLeaderFacing, idle.data(),
                        idle.size(), taken.data(), taken.size(), sees, pathClear, x, y, z))
                    return FormationSlotRead::Replaced;
                if (!standLeader)
                    return read;
                auto const spot = WorldPosition(correcting ? standLeader : bot);
                std::tie(x, y, z) = std::tie(spot.x, spot.y, spot.z);
                return FormationSlotRead::Replaced;
            };
            FormationStationTick(memory, formation->GetSerial(), botX, botY, leaderX, leaderY,
                followTarget->GetOrientation(), loc.x, loc.y, loc.z, loc.mapId,
                sServerFacade.isMoving(bot), nowMs, sServerFacade.isMoving(followTarget),
                [&](float& x, float& y, float& z, bool leaderStands) {
                    auto read = readSlot(x, y, z, leaderStands);
                    if (read == FormationSlotRead::NoSpot || read == FormationSlotRead::Waiting)
                        return read;
                    if (floorLeader)
                        memory.floorSlot = {x, y, z};
                    WorldPosition spot(bot->GetMapId(), x, y, z);
                    if (doorNearby)
                    {
                        auto const doorRead = PlayerDungeonFollowSpot(ai, bot, spot, true);
                        if (doorRead == FormationSlotRead::NoSpot || doorRead == FormationSlotRead::Waiting)
                            return doorRead;
                        if (doorRead == FormationSlotRead::Replaced)
                            read = doorRead;
                    }
                    if (!pointAllowed(spot.x, spot.y, spot.z) ||
                        (floorLeader && memory.floorChecks.Refused({spot.x, spot.y, spot.z})))
                        return FormationSlotRead::NoSpot;
                    if (proveAtFeet && !(apartYd > 0.0f) &&
                        FormationStationDistance(botX, botY, spot.x, spot.y) <= kFormationStationEnterYd)
                    {
                        LeaderFloorPoint const feet{botX, botY, botZ};
                        auto const reaches = memory.floorChecks.Reaches(feet, feet, nowMs, [&] {
                            return DungeonFollowFloorReaches(ai, bot, {botX, botY, botZ}, floorLeader, true);
                        }, true);
                        if (reaches == false)
                            lastMove.BlockFollow(floorLeader->GetGUID(), true);
                        if (!reaches.value_or(false))
                        {
                            memory.settled = false;
                            return reaches ? FormationSlotRead::NoSpot : FormationSlotRead::Waiting;
                        }
                    }
                    x = spot.x;
                    y = spot.y;
                    z = spot.z;
                    return read;
                }, apartYd, correcting);
            memory.doorRevision = doorRevision;
            ai::NoteFollowPlace(bot, followTarget, memory.slotX, memory.slotY, memory.slotZ,
                ai::FormationStationPlaceWhy(memory));
            bool const exitSlot = FormationStationDropExitSlot(memory, [&](float x, float y, float z) {
                return ExitRefusesSpot(bot, bot->GetMap(), x, y, z); // the slot, and the walk to it
            });
            if (exitSlot || refusedLanding || FormationStationDropsSlot(before, memory.slotRead))
                FormationEndSlotMove(bot, followTarget, memory);
            if (standLeader && memory.settled && !memory.wantWalk && !sServerFacade.isMoving(bot) &&
                (memory.slotRead == FormationSlotRead::Clear || memory.slotRead == FormationSlotRead::Replaced))
                lastMove.formationStand.placed = true;
            if (!memory.wantWalk)
                return false;
            if (memory.slotRead == FormationSlotRead::Replaced)
            {
                loc.x = memory.slotX;
                loc.y = memory.slotY;
                loc.z = memory.slotZ;
            }

            // A slot whose CORE move point sinks is no station: a point over
            // a thin floor above magma is dry at the navmesh z and liquid
            // level - 2 at the clamp (MagmaHazardPolicy.h, MagmaAtMoveZ). A
            // dry navmesh z above the clamp is a floor MoveTo walks, so only
            // a clamp the navmesh cannot rescue skips the station. The probe
            // runs only when a walk is needed, never on a settled bot.
            if (MagmaGuardApplies(bot->GetMap()->IsDungeon()))
            {
                ai::MagmaMoveProbe const move = ai::MagmaAtMoveZ(bot, loc.x, loc.y, loc.z);
                if (move.moveInMagma)
                {
                    time_t const now = time(nullptr);
                    if (!stationMagmaLogAt || now - stationMagmaLogAt >= 10)
                    {
                        stationMagmaLogAt = now;
                        TB_LOG_BASIC("TortoiseBots: %s: magma formation station at %.1f %.1f %.1f: move z %.1f, "
                            "navmesh z %.1f (map %u)", bot->GetName().c_str(), loc.x, loc.y, loc.z, move.moveZ,
                            move.navmeshZ, bot->GetMapId());
                    }
                    if (ai::PlanMagmaMoveZ(true, move.moveInMagma, move.navmeshDry, move.navmeshZ, move.moveZ) ==
                        ai::MagmaMoveZPlan::Refuse)
                    {
                        memory.walking = false;
                        memory.wantWalk = false;
                        return false;
                    }
                }
            }
            return true;
        }

    private:
        time_t stationMagmaLogAt = 0;
    };

    // #1265: a running core follow picks its own spot at each update and knows no exit: beside one it is stopped, and the follow
    // action then walks a checked spot (HoldFollowOutOfExit).
    class ExitFollowTrigger : public Trigger
    {
    public:
        ExitFollowTrigger(PlayerbotAI* ai) : Trigger(ai, "exit follow", 1) {}

        virtual bool IsActive() override
        {
            // On a transport HoldFollowOutOfExit does not hold the follow, so a stopped one would only start again.
            if (bot->GetTransport() || bot->GetMotionMaster()->GetCurrentMovementGeneratorType() != FOLLOW_MOTION_TYPE)
                return false;
            Unit* target = AI_VALUE(Unit*, "follow target");
            // No spot is judged: the running follow keeps the angle it was started with, not the formation's moved slot. The
            // reach is the two bodies', never wider than HoldFollowOutOfExit's, so a stopped follow is not started again.
            return target && sServerFacade.GetChaseTarget(bot) == target &&
                ai::FollowNearExit(bot, target, bot->GetCombatReach() + target->GetCombatReach());
        }
    };

    class StopFollowTrigger : public Trigger
    {
    public:
        StopFollowTrigger(PlayerbotAI* ai, std::string name = "stop follow", int checkInterval = 2) : Trigger(ai, name, checkInterval) {}

        virtual bool IsActive() override
        {
            Unit* followTarget = AI_VALUE(Unit*, "follow target");

            if (!followTarget)
                return true;

            if (bot->GetTransport() != followTarget->GetTransport())
                return true;

            //We need to land or liftoff.
            if (followTarget->IsInFlight())
                return true;

            return false;
        }
    };

    // The three wander rows split the band the same way: the two `can free
    // move` answers at AiPlayerbot.WanderMinDistance and WanderMaxDistance.
    class WanderBandTrigger : public Trigger
    {
    public:
        WanderBandTrigger(PlayerbotAI* ai, std::string name, int checkInterval = 2) : Trigger(ai, name, checkInterval) {}

    protected:
        WanderBand Band()
        {
            return WanderBandFromFreeMove(AI_VALUE2(bool, "can free move", "wandermin"),
                                          AI_VALUE2(bool, "can free move", "wandermax"));
        }
    };

    class WanderFarTrigger : public WanderBandTrigger
    {
    public:
        WanderFarTrigger(PlayerbotAI * ai, std::string name = "wander far", int checkInterval = 2)
            : WanderBandTrigger(ai, name, checkInterval) {
        }

        bool IsActive() override
        {
            return Band() == WanderBand::Far;
        }
    };

    class WanderMediumTrigger : public WanderBandTrigger
    {
    public:
        WanderMediumTrigger(PlayerbotAI* ai, std::string name = "wander medium", int checkInterval = 2) : WanderBandTrigger(ai, name, checkInterval) {}

        bool IsActive() override
        {
            return Band() == WanderBand::Medium;
        }
    };

    class WanderNearTrigger : public StopFollowTrigger
    {
    public:
        WanderNearTrigger(PlayerbotAI* ai, std::string name = "wander near", int checkInterval = 2) : StopFollowTrigger(ai, name, checkInterval) {}

        bool IsActive() override
        {
            if (StopFollowTrigger::IsActive())
                return true;

            return WanderBandFromFreeMove(AI_VALUE2(bool, "can free move", "wandermin"),
                                          AI_VALUE2(bool, "can free move", "wandermax")) == WanderBand::Near;
        }
    };

    class WaitForAttackSafeDistanceTrigger : public Trigger
    {
    public:
        WaitForAttackSafeDistanceTrigger(PlayerbotAI* ai, std::string name = "wait for attack safe distance") : Trigger(ai, name) {}

        virtual bool IsActive() override
        {
            if (WaitForAttackStrategy::ShouldWait(ai))
            {
                // Do not move if stay strategy is set
                if (!ai->HasStrategy("stay", ai->GetState()))
                {
                    // Do not move if currently being targeted
                    const bool isBeingTargeted = !bot->getAttackers().empty();
                    if (!isBeingTargeted)
                    {
                        Unit* target = AI_VALUE(Unit*, "current target");
                        if (target)
                        {
                            const float safeDistance = WaitForAttackStrategy::GetSafeDistance();
                            const float safeDistanceThreshold = WaitForAttackStrategy::GetSafeDistanceThreshold();
                            const float distanceToTarget = sServerFacade.GetDistance2d(bot, target);
                            if ((distanceToTarget <= (safeDistance + safeDistanceThreshold)) &&
                                (distanceToTarget >= (safeDistance - safeDistanceThreshold)))
                                return false;
                            // dmn-r9c: under a stand pull's leash the member stays at the stand (the pack comes to it); read last,
                            // only when the walk would go out.
                            return !StandPullSafeDistanceWalkOffFor(ai, bot);
                        }
                    }
                }
            }

            return false;
        }
    };

    class OutOfFreeMoveRangeTrigger : public Trigger
    {
    public:
        OutOfFreeMoveRangeTrigger(PlayerbotAI* ai, std::string name = "out of free move range") : Trigger(ai, name) {}

        virtual bool IsActive() override
        {
            if (Player* const healer = ai->PartyRaiseCompanyHealer())
                return ai->PartyRaiseCompanyFollowNeeded(healer);
            if (ai->IsFollowDrinkHold())
                return false;
            auto const& shore = ai->GetOwnerShoreTrail();
            if (ai->OwnerShoreReady() && shore.Wet())
                return shore.ProbeDue(WorldTimer::getMSTime()) || !shore.spline;
            return !AI_VALUE(bool, "can free move");
        };
    };
}
