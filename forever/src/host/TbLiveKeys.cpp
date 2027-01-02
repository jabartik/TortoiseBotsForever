#include "host/TbLiveKeys.h"

#include "host/TbConfigKeys.gen.h"
#include "runtime/PoolSpawnPolicy.h"

#include "Config.h"
#include "Log.h"

#include <algorithm>
#include <string_view>

namespace tbhost
{
namespace livekeys
{
namespace
{
Keys keys;
}

Keys const& Get()
{
    return keys;
}

void LoadConfig()
{
    Keys k;
    auto const flag = [](char const* name, bool def) { return sConfigMgr->GetBoolDefault(name, def, true); };
    auto const number = [](char const* name, std::int32_t def) { return std::int32_t(sConfigMgr->GetIntDefault(name, def, true)); };
    k.restCapExtend = flag("TortoiseBots.Run.RestCapExtend", true);
    k.questSteps = flag("TortoiseBots.Run.QuestSteps", true);
    k.lootAheadOnDeath = flag("TortoiseBots.Run.LootAheadOnDeath", true);
    k.wipeReturnOwnStand = flag("TortoiseBots.Run.WipeReturnOwnStand", false);
    k.lootAheadInCombat = flag("TortoiseBots.Run.LootAheadInCombat", true);
    k.standPullShotAbortYd = sConfigMgr->GetFloatDefault("TortoiseBots.Run.StandPullShotAbortYd", 0.0f, true);
    k.corpseLootPathCache = flag("TortoiseBots.Run.CorpseLootPathCache", false);
    k.selfRecover = flag("TortoiseBots.Run.SelfRecover", true);
    k.tetherIdleGuard = flag("TortoiseBots.Run.TetherIdleGuard", true);
    k.tetherHoldAfterChecks = flag("TortoiseBots.Run.TetherHoldAfterChecks", false);
    k.midBindResume = flag("TortoiseBots.Run.MidBindResume", true);
    k.enterServerAreaTriggers = flag("TortoiseBots.Run.EnterServerAreaTriggers", false);
    k.gmObserver = flag("TortoiseBots.Run.GmObserver", true);
    k.restDrinkFirst = flag("TortoiseBots.Run.RestDrinkFirst", false);
    k.chasePathCache = flag("TortoiseBots.Run.ChasePathCache", true);
    k.blinkIdleGuard = flag("TortoiseBots.Run.BlinkIdleGuard", false);
    k.leashLivePath = flag("TortoiseBots.Run.LeashLivePath", false);
    k.hunterLoneWolf = flag("TortoiseBots.Run.HunterLoneWolf", false);
    k.hunterStepOutRealRange = flag("TortoiseBots.Run.HunterStepOutRealRange", false);
    k.hunterStuckMelee = flag("TortoiseBots.Run.HunterStuckMelee", false);
    k.idlePackFloor = flag("TortoiseBots.Run.IdlePackFloor", true);
    k.playerTankGuide = flag("TortoiseBots.Run.PlayerTankGuide", false);
    k.playerTankGuideRaid = flag("TortoiseBots.Run.PlayerTankGuideRaid", false);
    k.rogueShank = flag("TortoiseBots.Run.RogueShank", true);
    k.recallWalkFirst = flag("TortoiseBots.Run.RecallWalkFirst", true);
    k.standHoldWalkFirst = flag("TortoiseBots.Run.StandHoldWalkFirst", false);
    k.memberFloorRescue = flag("TortoiseBots.Run.MemberFloorRescue", false);
    k.thrownFloorNet = flag("TortoiseBots.Run.ThrownFloorNet", true);
    k.blinkMindsLanding = flag("TortoiseBots.Run.BlinkMindsLanding", true);
    k.ownStepsShutDoors = flag("TortoiseBots.Run.OwnStepsShutDoors", true);
    k.ownStepsShutDoorsRaid = flag("TortoiseBots.Run.OwnStepsShutDoorsRaid", false);
    k.playerKeepClearOfIdle = flag("TortoiseBots.Player.KeepClearOfIdle", true);
    k.playerHunterDeadZone = flag("TortoiseBots.Player.HunterDeadZone", false);
    k.playerCommands = flag("TortoiseBots.Player.Commands", true);
    k.partyChat = flag("TortoiseBots.PartyChat.Enable", false);
    k.engineByDefault = flag("TortoiseBots.Slice.EngineByDefault", false);
    k.restHealthPct = std::clamp(number("TortoiseBots.Slice.RestHealthPct", 90), 0, 100);
    k.restManaPct = std::clamp(number("TortoiseBots.Slice.RestManaPct", 80), 0, 100);
    k.guildOrderBotRank = flag("TortoiseBots.World.GuildOrderBotRank", true);
    k.gatherTrips = flag("TortoiseBots.World.GatherTrips", true);
    k.professions = flag("TortoiseBots.World.Professions", true);
    k.botResurrectionSickness = flag("TortoiseBots.World.BotResurrectionSickness", false);
    k.allFlightPaths = flag("TortoiseBots.World.AllFlightPaths", true);
    k.isolatedMapPortalExit = flag("TortoiseBots.World.IsolatedMapPortalExit", true);
    k.worldAuction = flag("TortoiseBots.World.Auction", true);
    k.tacticalOrders = flag("TortoiseBots.Orders.Tactical", true);
    k.objectUseCommands = flag("TortoiseBots.ObjectUse.Commands", false);
    k.ritualFill = flag("TortoiseBots.RitualFill.Enable", true);
    k.ritualFillRangeYd = std::clamp(number("TortoiseBots.RitualFill.Range", 30), 1, 100);
    k.ritualFillHoldSeconds = std::clamp(number("TortoiseBots.RitualFill.HoldSeconds", 120), 1, 600);
    k.poolClientPairs = flag("TortoiseBots.Pool.ClientPairs", false);
    k.recoverMissingRegistry = flag("TortoiseBots.Pool.RecoverMissingRegistry", true);
    k.surnames = flag("TortoiseBots.Names.Surnames", true);
    k.scatterMinLevel = TortoiseBots::NormalizeScatterMinLevel(
        number("TortoiseBots.Pool.ScatterMinLevel", std::int32_t(TortoiseBots::kScatterMinLevel)));
    k.testAccounts = sConfigMgr->GetStringDefault("TortoiseBots.Create.TestAccounts", "", true);
    k.returnBotsMinutes = std::clamp(number("TortoiseBots.Player.ReturnBotsMinutes", 0), 0, 1440);
    k.dashboardEnable = flag("TortoiseBots.Dashboard.Enable", true);
    k.dashboardLiveHits = flag("TortoiseBots.Dashboard.LiveHits", true);
    k.dashboardHttpPort = number("TortoiseBots.Dashboard.HttpPort", 0);
    k.rateTalent = sConfigMgr->GetFloatDefault("Rate.Talent", 1.0f, true);
    k.coreAhBot = flag("AuctionHouseBot.Seller.Enabled", false) || flag("AuctionHouseBot.Buyer.Enabled", false);
    keys = std::move(k);
}

void LogMissing()
{
    // A value no conf holds: a key that answers it is in no conf file and in no environment variable.
    constexpr std::string_view kAbsent = "\x01";
    std::size_t missing = 0;
    for (char const* name : kConfigKeys)
    {
        if (sConfigMgr->GetStringDefault(name, kAbsent, true) != kAbsent)
            continue;
        ++missing;
        TC_LOG_DEBUG("tortoisebots", "TortoiseBots: setting {} is not in the conf", name);
    }
    if (missing)
        TC_LOG_WARN("tortoisebots", "TortoiseBots: {} settings are missing in the conf and use their defaults", missing);
}
} // namespace livekeys
} // namespace tbhost
