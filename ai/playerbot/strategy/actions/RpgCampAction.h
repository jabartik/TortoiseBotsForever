#pragma once

#include "MovementActions.h"

class GameObject;

namespace ai
{
    // The camp step of a free bot: walk to a spot and light a WoW Forever campfire there, or sit down at a fire it passes,
    // then sit through the core's rest until its stay ends or the fire goes out (RpgCampTrigger starts it).
    class RpgCampAction : public MovementAction
    {
    public:
        RpgCampAction(PlayerbotAI* ai, std::string name = "rpg camp") : MovementAction(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    namespace camp
    {
        // A spawned campfire (spell focus 4) within `range` of the point; `skipOwnerGuid` skips that character's fire.
        GameObject* FindCampfireNear(Player* bot, float x, float y, float z, float range, ObjectGuid skipOwnerGuid = ObjectGuid::Empty);
        // Seconds the fire has left; true (and 0) for a fire of the world, which never goes out.
        bool CampfireUnlimited(GameObject* fire, uint32& leftSec);
        // The index in CampMgr::GetFireKits() of the best fire the bot's skill lets it light, or -1.
        int PickFireKitFor(Player* bot);
        bool HostileCreatureNear(Player* bot, float range);

        void StartJoin(PlayerbotAI* ai, Player* bot, GameObject* fire, bool forced);
        void StartLight(PlayerbotAI* ai, Player* bot, int fireKit, uint32 spotId, uint32 mapId, uint32 zoneId,
            float x, float y, float z, float o, std::string const& name, bool forced);
    }
}
