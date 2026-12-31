#pragma once

// The settings the module asks for while the server runs. The core logs a warning at every read of a key the conf lacks,
// and a conf from before an update lacks every new key, so a read in a tick, a trigger or a command flooded the server
// log. These are read once at every config load (the start and `.reload config`, the same moments a change took effect
// before) and answered from memory. Every other setting is read by its owner's own load function.

#include <cstdint>
#include <string>

namespace tbhost
{
namespace livekeys
{
struct Keys
{
    // The run leader.
    bool restCapExtend = true;              // TortoiseBots.Run.RestCapExtend
    bool questSteps = true;                 // TortoiseBots.Run.QuestSteps
    bool lootAheadOnDeath = true;           // TortoiseBots.Run.LootAheadOnDeath
    bool wipeReturnOwnStand = false;        // TortoiseBots.Run.WipeReturnOwnStand
    bool lootAheadInCombat = true;          // TortoiseBots.Run.LootAheadInCombat
    float standPullShotAbortYd = 0.0f;      // TortoiseBots.Run.StandPullShotAbortYd
    bool corpseLootPathCache = false;       // TortoiseBots.Run.CorpseLootPathCache
    bool selfRecover = true;                // TortoiseBots.Run.SelfRecover
    bool tetherIdleGuard = true;            // TortoiseBots.Run.TetherIdleGuard
    bool tetherHoldAfterChecks = false;     // TortoiseBots.Run.TetherHoldAfterChecks
    bool midBindResume = true;              // TortoiseBots.Run.MidBindResume
    bool enterServerAreaTriggers = false;   // TortoiseBots.Run.EnterServerAreaTriggers
    bool gmObserver = true;                 // TortoiseBots.Run.GmObserver
    bool restDrinkFirst = false;            // TortoiseBots.Run.RestDrinkFirst
    bool chasePathCache = true;             // TortoiseBots.Run.ChasePathCache
    bool blinkIdleGuard = false;            // TortoiseBots.Run.BlinkIdleGuard
    bool leashLivePath = false;             // TortoiseBots.Run.LeashLivePath
    bool hunterLoneWolf = false;            // TortoiseBots.Run.HunterLoneWolf
    bool hunterStepOutRealRange = false;    // TortoiseBots.Run.HunterStepOutRealRange
    bool hunterStuckMelee = false;          // TortoiseBots.Run.HunterStuckMelee
    bool idlePackFloor = true;              // TortoiseBots.Run.IdlePackFloor
    bool playerTankGuide = false;           // TortoiseBots.Run.PlayerTankGuide
    bool playerTankGuideRaid = false;       // TortoiseBots.Run.PlayerTankGuideRaid
    bool rogueShank = true;                 // TortoiseBots.Run.RogueShank
    bool recallWalkFirst = true;            // TortoiseBots.Run.RecallWalkFirst
    bool standHoldWalkFirst = false;        // TortoiseBots.Run.StandHoldWalkFirst
    bool memberFloorRescue = false;         // TortoiseBots.Run.MemberFloorRescue
    bool thrownFloorNet = true;             // TortoiseBots.Run.ThrownFloorNet
    bool blinkMindsLanding = true;          // TortoiseBots.Run.BlinkMindsLanding
    bool ownStepsShutDoors = true;          // TortoiseBots.Run.OwnStepsShutDoors
    bool ownStepsShutDoorsRaid = false;     // TortoiseBots.Run.OwnStepsShutDoorsRaid
    // The bots' world and orders.
    bool playerKeepClearOfIdle = true;     // TortoiseBots.Player.KeepClearOfIdle
    bool playerHunterDeadZone = false;     // TortoiseBots.Player.HunterDeadZone
    bool playerCommands = true;            // TortoiseBots.Player.Commands
    bool partyChat = false;                // TortoiseBots.PartyChat.Enable
    bool engineByDefault = false;           // TortoiseBots.Slice.EngineByDefault, as written (the dashboard shows it)
    std::int32_t restHealthPct = 90;        // TortoiseBots.Slice.RestHealthPct, 0..100
    std::int32_t restManaPct = 80;          // TortoiseBots.Slice.RestManaPct, 0..100
    bool guildOrderBotRank = true;          // TortoiseBots.World.GuildOrderBotRank
    bool gatherTrips = true;                // TortoiseBots.World.GatherTrips
    bool professions = true;                // TortoiseBots.World.Professions
    bool botResurrectionSickness = false;   // TortoiseBots.World.BotResurrectionSickness
    bool allFlightPaths = true;             // TortoiseBots.World.AllFlightPaths
    bool isolatedMapPortalExit = true;      // TortoiseBots.World.IsolatedMapPortalExit
    bool worldAuction = true;               // TortoiseBots.World.Auction
    bool tacticalOrders = true;             // TortoiseBots.Orders.Tactical
    bool objectUseCommands = false;         // TortoiseBots.ObjectUse.Commands
    bool ritualFill = true;                 // TortoiseBots.RitualFill.Enable
    std::int32_t ritualFillRangeYd = 30;    // TortoiseBots.RitualFill.Range, 1..100
    std::int32_t ritualFillHoldSeconds = 120; // TortoiseBots.RitualFill.HoldSeconds, 1..600
    bool poolClientPairs = false;           // TortoiseBots.Pool.ClientPairs
    bool recoverMissingRegistry = true;     // TortoiseBots.Pool.RecoverMissingRegistry
    bool surnames = true;                   // TortoiseBots.Names.Surnames
    std::uint32_t scatterMinLevel = 10;     // TortoiseBots.Pool.ScatterMinLevel, normalised
    std::string testAccounts;               // TortoiseBots.Create.TestAccounts
    std::int32_t returnBotsMinutes = 0;    // TortoiseBots.Player.ReturnBotsMinutes, 0..1440
    bool dashboardEnable = true;            // TortoiseBots.Dashboard.Enable
    bool dashboardLiveHits = true;          // TortoiseBots.Dashboard.LiveHits
    std::int32_t dashboardHttpPort = 0;     // TortoiseBots.Dashboard.HttpPort; 0: not set (the launcher's default)
    // The core's own keys the module asks for.
    float rateTalent = 1.0f;                // Rate.Talent
    bool coreAhBot = false;                 // AuctionHouseBot.Seller.Enabled or .Buyer.Enabled
};

// World thread only, at every config load and before the other loads. Bots read on map threads, which do not run while
// the config loads.
void LoadConfig();
Keys const& Get();

// One line for the whole conf: how many of the module's settings (TbConfigKeys.gen.h) it lacks. The names at debug level.
void LogMissing();
} // namespace livekeys
} // namespace tbhost
