#pragma once
#include "playerbot/PlayerbotAI.h"
#include "MovementActions.h"
#include "playerbot/policy/death/PartyGhostPolicy.h"

class WorldLocation;

namespace ai
{
    // The world_safe_locs id of the door a managed bot released inside a dungeon
    // revives at, nearest its corpse (CorpseEntrancePolicy.h RepopEntranceRules,
    // validated maps only). 0: no answer, the core keeps its own entrance.
    uint32 PickRepopEntrance(Player* bot, uint32 dungeonMapId, float corpseX, float corpseY, float corpseZ);

    // #1265: the group's fixed repop door goes when the wipe is over (a member calm again in the instance) or the group is gone.
    void RepopDoorDrop(uint32 instanceId, uint64 groupKey);
    void RepopDoorDropGroup(uint64 groupKey);

    // The host tells where a managed bot stands in a dungeon; the first of each instance is kept (#1265).
    void NoteDungeonArrival(Player* bot);

    // The map's first entrance trigger (areatrigger_teleport into the bot's dungeon map; with several doors, UnrecordedDoorRef's)
    // as a world_safe_locs id, when the instance script has no entrance of its own (a fresh instance: Map.cpp only restores one from a saved lock). 0 when the
    // instance has its own entrance, has no script, or no trigger leads in (#1272).
    // A caller that can use the portal's landing directly may ask for it even when it has no safe-location row.
    uint32 MapEntranceFallbackDoor(Player* bot, WorldLocation const** landing = nullptr);

    // No enemy would wake on the bot coming back where it is (a player's party outdoors, PartyGhostPolicy.h).
    bool PartyReviveSafeHere(Player* bot);

	class ReviveFromCorpseAction : public MovementAction
    {
	public:
		ReviveFromCorpseAction(PlayerbotAI* ai) : MovementAction(ai, "revive from corpse") {}
        virtual bool Execute(Event& event) override;
    };

    class FindCorpseAction : public MovementAction
    {
    public:
        FindCorpseAction(PlayerbotAI* ai) : MovementAction(ai, "find corpse") {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;

    private:
        // A released ghost of a player's party outdoors, on the body's map. False: the ordinary corpse run goes on;
        // true: `result` is the action's answer.
        bool PartyGhost(Corpse* corpse, bool corpseRunOrdered, bool& result);
        TortoiseBots::partyghost::GhostWait ghostWait_;
    };

	class SpiritHealerAction : public MovementAction
    {
	public:
	    SpiritHealerAction(PlayerbotAI* ai, std::string name = "spirit healer") : MovementAction(ai,name) {}
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    private:
        bool ShouldApplyResurrectionSickness();
    };
}
