#pragma once
#include "playerbot/PlayerbotAI.h"

#include "playerbot/strategy/Action.h"
#include "MovementActions.h"
#include "GenericActions.h"
#include "playerbot/TravelMgr.h"
#include "playerbot/policy/travel/TravelPickSlicePolicy.h"

#include <chrono>
#include <map>
#include <unordered_map>
#include <utility>

namespace ai
{
    // Drops every saved sliced-pick resume. A quest destination reload calls
    // this before it frees the old destinations, so the next tick restarts
    // (or parks) instead of resuming a scan with dangling destination pointers.
    void InvalidateTravelPickResumes();

    const std::vector<uint32> travelPartitions = { 100, 250, 500, 1000, 2000, 3000, 4000, 5000, 6000, 10000, 50000, 100000, 500000 };
    // The pool pick's shared route verdict: waypoints plus the legs between
    // them, hostile-town cells, area levels, cross-continent transfers. Kept
    // in this TU so its five-minute per-candidate cache stays in one place;
    // the ordered town-errand window reuses it instead of re-implementing it.
    // `avoidTownsOverride`: -1 follows the pool rule (masterless pool bots
    // only); 0/1 forces the town gate off/on. Downtime bots have a real
    // master yet walk alone, so the window passes 1.
    bool SharedRouteIsSurvivable(Player* bot, WorldPosition* position, std::string& blocker,
        int avoidTownsOverride = -1);

    // The same walk for a guild-order leg: an order trip can fly, so it refuses
    // ground above the bot's own level instead of the pool's +5 margin. Farm
    // destinations already obey zone level <= bot level; this covers the
    // corridor between the bot and the zone (Silithus/Winterspring at 55-57).
    // `allowHighStartSameZoneWalk`: a bot standing above its level may cross
    // its own start zone to leave it; pass false when the destination is in
    // that zone and the caller can hand over on the spot, so the walk-out
    // exemption does not hide a high walk to the box.
    bool SharedOrderRouteIsSurvivable(Player* bot, WorldPosition* position, std::string& blocker,
        int avoidTownsOverride = -1, bool allowHighStartSameZoneWalk = true);

    // The same verdict plus the travel graph's route length (walk, taxi, boat
    // edges) and its time, cached with it. The farm planner ranks zones by
    // the journey the bot would actually take, not the straight line.
    bool SharedOrderRouteLength(Player* bot, WorldPosition* position, float& routeYd,
        std::string& blocker, float* routeSecondsOut = nullptr, int avoidTownsOverride = -1);

    // SharedRouteIsSurvivable's live cached verdict only, never a search: 1 ok, 0 blocked (blocker set), -1 none cached.
    int SharedRouteVerdictCached(Player* bot, WorldPosition* position, std::string& blocker,
        int avoidTownsOverride = -1);

    // A companion standing inside a dungeon or raid must not run autonomous
    // travel selection (issue #388): a real player master bypasses activity
    // throttling, so its travel strategy - granted in the open world and never
    // revoked on zone-in - would otherwise run the destination search on the
    // world tick. Shared by the request, choose and move travel actions; see
    // TravelInstancePolicy.h for the pure decision.
    bool TravelBlockedInsideInstance(PlayerbotAI* ai);

    // Decide-once flight plan (#426): evaluates fly-or-walk for a freshly
    // set travel target and stores the verdict on manual values. Defined in
    // MoveToTravelTargetAction.cpp (owns the boarding helper); called from
    // ChooseTravelTargetAction::setNewTarget. Returns whether a plan was
    // stored. `force` lets a leg that already lost the walk to deaths take a
    // taxi even where the landing saves less than the normal worthwhile walk.
    bool DecideFlightPlanForTarget(PlayerbotAI* ai, Player* bot, TravelTarget const* target,
        bool force = false);

    // The same evaluation without storing the plan: a plan-time probe asks
    // whether the order leg could board a taxi to this point right now. The
    // farm planner runs it on a zone's best spots so it never offers a zone
    // whose only roads are refused on the next travel tick. `routeYd`, when
    // given, receives the boarded route's length for plan ranking;
    // `routeSeconds` its walk and flight time.
    bool EvaluateFlightPlan(Player* bot, WorldPosition const& location, bool orderTrip, bool force,
        uint32_t& fromNode, uint32_t& toNode, float* routeYd = nullptr, float* routeSeconds = nullptr);

    class ChooseTravelTargetAction : public Action {
    public:
        ChooseTravelTargetAction(PlayerbotAI* ai, std::string name = "choose travel target") : Action(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        static void ReportTravelTarget(Player* bot, Player* requester, TravelTarget* newTarget, TravelTarget* oldTarget);
    public:
        // Resume scan state for one bot's pick. Lives in the caller's resume
        // store (ChooseTravelTargetAction.cpp), not in the action: actions
        // are re-created per execution while the pick spans visits.
        struct TravelPickScan
        {
            ai::TravelPickCursor cursor;
            std::unordered_map<TravelDestination*, bool> isActive;
            std::map<std::pair<TravelDestination*, WorldPosition*>, uint8_t> verdicts;
            std::map<uint32_t, bool> partitionSkipRolled;
            std::map<std::string, uint32> rejects;
        };
    protected:
        // Checks shared by every travel-target action (activity, movement,
        // no active target). isUseful adds the prepared-request check.
        bool CanChooseTravel();
        void setNewTarget(Player* requester, TravelTarget* newTarget, TravelTarget* oldTarget);

        bool SetBestTarget(Player* requester, TravelTarget* target, PartitionedTravelList& travelPartitions, bool onlyActive = true);
        // Sliced pick (issue #642): same scan as SetBestTarget, but stops at
        // the per-visit deadline and resumes from scan.cursor on the next
        // visit. scan persists per bot in the caller's resume store; verdicts
        // let a resumed visit skip already-rejected candidates without
        // re-running their gates. Returns Found (target set), NotFound
        // (list exhausted), or Yielded (deadline hit, resume next visit).
        // The candidate order is never re-sorted, so a resumed pick accepts
        // the same target as an uninterrupted scan.
        ai::TravelPickOutcome SetBestTargetSliced(Player* requester, TravelTarget* target,
            PartitionedTravelList& travelPartitions, bool onlyActive, TravelPickScan& scan,
            uint64_t budgetUs, std::chrono::steady_clock::time_point visitStart);
        // Why the last SetBestTarget refused every point ("inactive=4,area=2"), for the TravelSearchEmpty row.
        std::string lastRejectReasons;
    public:
        static DestinationList FindDestination(PlayerTravelInfo info, std::string name, bool zones = true, bool npcs = true, bool quests = true, bool mobs = true, bool bosses = true, bool gather = true);
    private:
#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "choose travel target"; } //Must equal iternal name
        virtual std::string GetHelpDescription()
        {
            return "This action is used to select a target for the bots to travel to.\n"
                "Bots will travel to specific places for specific reasons.\n"
                "For example bots will travel to a vendor if they need to sell stuff\n"
                "The current destination or those of group members are also options.";
        }
        virtual std::vector<std::string> GetUsedActions() { return {}; }
        virtual std::vector<std::string> GetUsedValues() { return { "travel target", "group or", "should sell","can sell","can ah sell","should repair","can repair","following party","near leader","should get money","can fight equal","can fight elite","can fight boss","can free move","rpg target","attack target",}; }
#endif
    };

    class ChooseGroupTravelTargetAction : public ChooseTravelTargetAction {
    public:
        ChooseGroupTravelTargetAction(PlayerbotAI* ai, std::string name = "choose group travel target") : ChooseTravelTargetAction(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class RefreshTravelTargetAction : public ChooseTravelTargetAction {
    public:
        RefreshTravelTargetAction(PlayerbotAI* ai, std::string name = "refresh travel target") : ChooseTravelTargetAction(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class ResetTargetAction : public ChooseTravelTargetAction {
    public:
        ResetTargetAction(PlayerbotAI* ai, std::string name = "reset travel target") : ChooseTravelTargetAction(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    // The way off a map the travel graph cannot take a bot off (TravelNodeMap::IsMapIsolated): walk to a teleport
    // portal on the map that lands elsewhere, use it, and - when the object's own use is refused for a bot - move the
    // bot to the portal spell's own destination. Pure decisions: policy/travel/IsolatedMapPortalPolicy.h.
    class UseExitPortalAction : public MovementAction {
    public:
        UseExitPortalAction(PlayerbotAI* ai, std::string name = "use exit portal") : MovementAction(ai, name) {}

        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
    };

    class RequestTravelTargetAction : public Action, public Qualified {
    public:
        RequestTravelTargetAction(PlayerbotAI* ai, std::string name = "request travel target") : Action(ai, name), Qualified() {}
    private:
        virtual bool Execute(Event& event) override;
        virtual bool isUseful() override;
        virtual bool isAllowed() const;
    };

    class RequestNamedTravelTargetAction : public RequestTravelTargetAction {
    public:
        RequestNamedTravelTargetAction(PlayerbotAI* ai, std::string name = "request named travel target") : RequestTravelTargetAction(ai, name) {}
    private:
        virtual bool Execute(Event& event) override;
        virtual bool isAllowed() const override;
    };

    class RequestQuestTravelTargetAction : public RequestTravelTargetAction {
    public:
        RequestQuestTravelTargetAction(PlayerbotAI* ai, std::string name = "request quest travel target") : RequestTravelTargetAction(ai, name) {}
    private:
        virtual bool Execute(Event& event) override;
        virtual bool isAllowed() const override;
    };

    class FocusTravelTargetAction : public ChatCommandAction {
    public:
        FocusTravelTargetAction(PlayerbotAI* ai, std::string name = "focus travel target") : ChatCommandAction(ai, name) {}

        virtual bool Execute(Event& event) override;

#ifdef GenerateBotHelp
        virtual std::string GetHelpName() { return "focus travel target"; } //Must equal iternal name
        virtual std::string GetHelpDescription()
        {
            return "This command specifies quests the bot should focus on.";
        }
        virtual std::vector<std::string> GetUsedActions() { return {}; }
        virtual std::vector<std::string> GetUsedValues() { return {}; }
#endif
    };
}
