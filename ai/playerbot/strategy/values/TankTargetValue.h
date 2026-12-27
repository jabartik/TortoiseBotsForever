#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"
#include "TargetValue.h"
#include "RtiTargetValue.h"
#include "TargetChangeNote.h"
#include "playerbot/policy/combat/TankReachEnemyPolicy.h"
#include "playerbot/policy/combat/TankPlayerPullPolicy.h"

namespace ai
{
    // The living boss named by its own kill_first row that has this tank as its victim, in a bot-led run; null: none.
    Unit* HeldKillFirstBoss(PlayerbotAI* ai, Player* bot);
    // Whether the tank holding `boss` may still taunt or walk to `foe` (AttackerOfNonTankPolicy.h HeldBossTankMayTake).
    bool HeldBossLetsTankTake(PlayerbotAI* ai, Player* bot, Unit* boss, Unit* foe);

    bool PlayerOpeningYieldsToHealer(PlayerbotAI* ai, Unit* opened, Unit* candidate);
    Unit* TankPlayerRescueTarget(PlayerbotAI* ai);
    bool TankPlayerRescueHandlesIntervene(PlayerbotAI* ai);
    bool TankPlayerRescueKeepsBoss(PlayerbotAI* ai);
    bool TankPlayerRescueRefuses(PlayerbotAI* ai, Unit* unit, bool outsideScan);
    bool TankPlayerLoosePickup(PlayerbotAI* ai);
    void NoteTankPlayerLooseHit(PlayerbotAI* ai, Unit* target);

    // The living kill-first boss of the run's row that binds this tank bot (TankBoundToKillFirstBoss), or null: what the
    // tank's target and its taunt pick read, so both keep the same rule.
    Unit* BoundKillFirstBoss(PlayerbotAI* ai, Player* bot);
    // Whether that binding refuses a single-target taunt at `target`: any unit but the boss, unless it beats a healer
    // under half health (BoundTankMayTaunt) and `spell` reaches it from where the tank stands.
    bool BoundTankLeavesTaunt(PlayerbotAI* ai, Player* bot, Unit* target, std::string const& spell, float range,
        std::uint32_t spellId);

    class TankTargetValue : public RtiTargetValue
	{
	public:
        TankTargetValue(PlayerbotAI* ai, std::string type = "rti", std::string name = "tank target") : RtiTargetValue(ai, type, name) {}

    public:
        Unit* Calculate() override;
        Unit* PlayerRescueTarget();
        bool PlayerRescueHandlesIntervene();
        bool PlayerRescueKeepsBoss();
        bool PlayerRescueRefuses(Unit* unit, bool outsideScan);
        bool PlayerLoosePickup();
        bool PlayerLooseReturnIs(Unit* target) const;
        void NotePlayerLooseHit(Unit* target);
        // TortoiseBots.Run.TankTakesReachEnemy: whether the assist changes from `current` to `tankTarget` for that rule.
        bool ReachSwitches(Unit* current, Unit* tankTarget);
        // ... and for a melee damage dealer's own value: the enemy he takes instead of the run's `focus` order, or null.
        Unit* FollowReachEnemy(Unit* focus);
        // This tank took `unit` instead of its pick.
        bool StandInIs(Unit* unit) const;

    private:
        Unit* PickPlayerRescue(Player* leader, Unit* heldBoss);
        Unit* PickLooseEnemy(TankLoosePickup<ObjectGuid> const& previous);
        bool PlayerRescueWay(Unit* unit, bool rememberRefusal = false);
        // The enemy in melee range taken instead of `picked`, whose walk is refused; null: `picked`.
        Unit* ReachStandIn(Unit* picked);
        bool ReachWalkRefused(Unit* target);
        bool ReachPickStronger(Unit* picked, std::list<ObjectGuid> const& targets);

        TargetPickNote lastTargetPick;
        ObjectGuid rescueVictim;
        bool rescueActive = false;
        ObjectGuid rescueBossLeader;
        std::vector<ObjectGuid> refusedRescues;
        TankLoosePickup<ObjectGuid> loosePickup;
        ObjectGuid looseReturn;
        ObjectGuid looseLeader;
        std::uint64_t looseTransition = 0;
        TankReachState reach;
        TankReachFollowState follow;
    };
}
