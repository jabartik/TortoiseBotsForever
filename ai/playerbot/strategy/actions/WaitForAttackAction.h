#pragma once
#include "playerbot/PlayerbotAI.h"
#include "MovementActions.h"
#include "GenericActions.h"
#include "playerbot/policy/combat/WaitStepPolicy.h"

namespace ai
{
   class WaitForAttackKeepSafeDistanceAction : public MovementAction
   {
   public:
       WaitForAttackKeepSafeDistanceAction(PlayerbotAI* ai) : MovementAction(ai, "wait for attack keep safe distance") {}
       virtual bool Execute(Event& event) override;

   private:
       bool GetBestPoint(Unit* target, Unit* enemy, float minDistance, float maxDistance,
           std::vector<WaitStepPack> const& packs, WorldPosition& out) const;
       float PartySideAngle(Unit* target, Unit* enemy, float meleeReach) const;
       bool IsEnemyClose(const WorldPosition& point, const std::list<ObjectGuid>& enemies) const;
       virtual bool isUsefulWhenStunned() override { return true; }

       uint32 lastSearchMs = 0;
   };
}
