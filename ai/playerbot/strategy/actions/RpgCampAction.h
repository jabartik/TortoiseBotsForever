#pragma once

#include "MovementActions.h"
#include "playerbot/policy/rpg/CampPolicy.h"
#include <string>
#include <vector>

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

        // The features at a fire (within the core's 20 yd), how many count against its limit and the limit.
        TortoiseBots::CampFeatureFacts ReadFireFeatures(GameObject* fire);
        // `wanted` names the feature the player chose; empty: the best one the camp lacks.
        TortoiseBots::CampFeaturePick PickFeatureFor(Player* bot, GameObject* fire, std::string const& wanted = std::string());
        // Milliseconds left of the bot's camp feature (or fire) cooldown; 0 when it may place one.
        uint32 FeatureCooldownMs(Player* bot, int featureKit);
        uint32 FireCooldownMs(Player* bot, int fireKit);
        // Remaining shared Camping cooldown in seconds (0 when ready or camps are off), and one-line camp summary.
        uint32 CampCooldownSec(Player* bot);
        std::string CampSummaryFor(Player* bot);

        // A placement (CampMgr::CampPlaceJob): walk to the spot, then the cast. Running until the object stands or it fails.
        enum class PlaceStep : uint8 { Running = 0, Done = 1, Failed = 2 };
        bool BeginFeatureJob(Player* bot, GameObject* fire, int featureKit, float angle, bool byOrder);
        void BeginFireJob(Player* bot, Player* master, int fireKit);
        PlaceStep TickPlaceJob(PlayerbotAI* ai, Player* bot);
        // Ends the bot's placement or fire lighting: the running cast stops and an item made for it that was not used is gone.
        void DropPlacement(Player* bot);
        // A pool bot at a fire puts down the best feature the camp lacks, once per fire. True when it started one.
        bool TryStartPoolFeature(Player* bot, GameObject* fire);

        // The party `campfire` order: the bot with the highest Cooking lights a fire next to the player unless one burns within
        // 15 yd, then each bot adds one missing feature, one after another. `wanted` (empty, or one entry per bot) names the
        // feature the player chose for a bot; those bots go first, so an automatic one never takes their slot. False with a refusal code and text. World thread.
        bool StartPartyOrder(Player* master, std::vector<Player*> const& bots, std::vector<std::string> const& wanted, std::string& code, std::string& detail);
        void TickPartyOrders();
    }
}
