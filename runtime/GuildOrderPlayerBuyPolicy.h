#pragma once

#include "GuildOrderContract.h"

#include <cstdint>

// Whether a player may give a Buy order directly: the addon window and the
// chat command share this gate, so both refuse together. Header-only and
// free of core types so the rule stays unit tested on its own
// (tools/test_guild_order_player_buy_policy.cpp). The supply chain never
// asks it: sub-orders, the auction-house step inside farm and craft orders,
// and whose gold is spent stay exactly as today.
namespace TortoiseBots
{
namespace GuildOrders
{

// A Buy order a player gives directly is refused while the switch is off.
// Farm and craft orders always pass; the chain's own buying never reaches here.
inline bool PlayerBuyOrderRefused(OrderType type, bool playerBuyEnabled)
{
    return type == OrderType::Buy && !playerBuyEnabled;
}

// Wire code for the refusal: a stable token the addon can read, outside the
// reason set so old addons show the message instead of a state.
inline char const* PlayerBuyRefusalCode()
{
    return "buy-disabled";
}

// Plain refusal line for `.bot order <bot> buy` give.
inline char const* PlayerBuyRefusal()
{
    return "Buy orders are turned off on this server. Give a Farm or Craft order instead.";
}

// Capability token sent while player Buy orders are refused. Absent means
// allowed, so older servers without the token keep today's behaviour.
inline char const* PlayerBuyCapToken()
{
    return "guild-order-nobuy";
}

// Which Farm orders a player may give (AiPlayerbot.GuildOrderPlayerFarm):
// herb and ore farming is reliable, creature drops and skins are not yet, so
// the default allows only items a herb or ore node gives. Craft sub-orders
// are not affected.
enum class PlayerFarmMode : uint32_t
{
    Off = 0,
    Nodes = 1, // herbs and ore only (default)
    All = 2,
};

inline PlayerFarmMode PlayerFarmModeFrom(uint32_t value)
{
    return value == 0 ? PlayerFarmMode::Off : (value >= 2 ? PlayerFarmMode::All : PlayerFarmMode::Nodes);
}

// Whether the mode lets a player farm an item with these sources.
inline bool PlayerFarmItemAllowed(PlayerFarmMode mode, uint8_t sources)
{
    if (mode == PlayerFarmMode::All)
        return true;
    if (mode == PlayerFarmMode::Off)
        return false;
    return (sources & (SourceHerb | SourceOre)) != 0;
}

inline bool PlayerFarmOrderRefused(OrderType type, PlayerFarmMode mode, uint8_t sources)
{
    return type == OrderType::Farm && !PlayerFarmItemAllowed(mode, sources);
}

inline char const* PlayerFarmRefusalCode()
{
    return "farm-disabled";
}

inline char const* PlayerFarmRefusal(PlayerFarmMode mode)
{
    return mode == PlayerFarmMode::Off
        ? "Farm orders are turned off on this server. Give a Craft or Enchant order instead."
        : "Bots farm herbs and ore for now; creature drops and skins are not ready yet.";
}

// Capability token sent while any player Farm order is allowed: an addon
// offers Farm only when it sees it.
inline char const* PlayerFarmCapToken()
{
    return "guild-order-farm";
}

// Sent with guild-order-farm while only herbs and ore are taken: the addon
// then offers only those Farm filters.
inline char const* PlayerFarmNodesCapToken()
{
    return "guild-order-farm-nodes";
}

} // namespace GuildOrders
} // namespace TortoiseBots
