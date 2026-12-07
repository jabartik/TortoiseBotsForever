#pragma once

// Per-guild bot rank for guild bank access (TBF #155): the rank every module-owned
// bot in a guild with a real player member is moved to, so the bots share one rank
// the master can open bank tabs to. Backed by `tortoise_bots_guild_bot_rank` (one
// row per guild, written when the player picks a rank with `.tb guildorder rank`);
// guilds without a row use the lowest rank. The on/off switch is
// TortoiseBots.World.GuildOrderBotRank.
//
// Also the order-permission gate (a real player of the bot's guild whose rank may
// edit officer notes) and the bank-access report `.tb guildorder access` prints.
//
// World thread only: the `.tb guildorder` commands, the guild join/login hooks,
// the startup pass and the order tick; the tick reads only the cached tab
// rights, so it never turns into a per-bot database read.
#include <cstdint>
#include <optional>
#include <string>

#include "host/TbHostGuildOrderAccessPure.h"

class Player;

namespace tbhost
{
namespace guild_order_access
{

// True when TortoiseBots.World.GuildOrderBotRank is on. Read on demand, so
// `.reload config` is enough to turn the rank rule off.
bool BotRankEnabled();

// Characters the module owns: a pool character, online or offline. Never a
// player's own character running as a bot.
bool IsOrderBot(uint32_t guidLow);

// Who an order may go to: a guild bot of the pool or a player's own alt running
// as a bot, never a hired companion. Guild membership is checked by the caller.
bool TakesGuildOrders(uint32_t guidLow);

// Stored choice for the guild, or nullopt when nobody picked one (or the store
// is unavailable).
std::optional<uint32_t> StoredBotRank(uint32_t guildId);

// Rank every bot in the guild should hold: the stored choice, or the guild's
// lowest rank when nothing was stored. 0 when the switch is off.
uint32_t WantedBotRank(uint32_t guildId, uint32_t rankCount);

// What `.tb guildorder access` reports for one guild.
struct AccessReport
{
    bool enabled = false;       // the switch is on and the guild has a rank
    uint32_t guildId = 0;
    uint32_t botRank = 0;       // rank order (0 = master, which is never the bot rank)
    std::string rankName;
    std::string tabsOk = "-";   // 1-based bank tabs the bot rank may deposit into
    std::string tabsDenied = "-";
    bool bankGold = false;      // a bank exists and the bot rank may withdraw gold
    bool canSetRank = false;    // the asker may run `.tb guildorder rank`
    bool canGiveOrders = false; // the asker may place, cancel or move orders
};

// Fills `out` for `asker` (null: the console). Always succeeds for an existing
// guild; `enabled` says whether the rank rule is active.
bool BuildAccessReport(uint32_t guildId, Player* asker, AccessReport& out);

// Store `wanted` (a rank order 1..lowest) and move every bot of the guild to it.
// Empty `outCode` = stored and applied (moved may be 0 when the guild has no real
// player member); otherwise `outCode`/`outDetail` are the refusal.
bool SetBotRank(uint32_t guildId, uint32_t wanted,
    std::string* outCode = nullptr, std::string* outDetail = nullptr, uint32_t* moved = nullptr);

// A bot joined the guild: give it the bot rank when the rule applies there. Called
// from the join path after the core accepted the member.
void ApplyBotRankOnJoin(Player* joiner, uint32_t guildId);

// The order-permission gate: a real player in the order's guild whose rank may edit
// officer notes. Console sends have no Player and skip it upstream.
bool MayGiveOrders(uint32_t guildId, Player* asker, std::string& outCode, std::string& outDetail);

// The rank-change gate: a real player whose rank may promote and demote.
bool MayChangeBotRank(uint32_t guildId, Player* asker, std::string& outCode, std::string& outDetail);

// Loads the stored ranks once at startup and runs the module's own CREATE when the
// table is missing. Called from TbScripts.cpp with the order store's load.
void LoadBotRankAtStartup();

// Brings a guild's bank into service for the orders it runs and answers whether
// the guild now has a bought tab the bot rank may use. A guild whose master is a
// bot buys tab 1 itself: the master deposits the shortfall into the guild bank
// (the module mints its purse like the other bot cheats) and the purchase goes
// through the core's Guild API. A player-led guild is never bought for. The bot
// rank is granted deposit and withdrawal on every bought tab for bot-led guilds
// and for guilds the rank rule applies in; the grant goes through the core's own
// Guild API, so it applies now when the guild master is online and is stored for
// the leader's next login otherwise. World thread only.
bool EnsureGuildBankAccess(uint32_t guildId);

// One shared answer for the delivery and craft legs: the guild has a bought tab
// and the bot's rank may use it for `op` (the guild master bypasses the rights).
// It does not check a vault in reach. Read from the characters database at most
// once a minute per guild and rank, so an order tick may ask it.
bool HasUsableGuildBank(Player const* bot, uint64_t guildId, GuildBankOp op);

// The startup pass over the loaded guilds: EnsureGuildBankAccess for each one.
// World thread only, once after the guilds and the bot pool are loaded.
void ApplyGuildBankAccessAtStartup();

// Runs the deferred grants of guilds whose tab was bought during the run (the
// core's own buy-tab event fires before the tab row is committed). Cheap when
// nothing is pending; the world tick calls it.
void FlushPendingGuildBankAccess();

// The login entry point: only a guild master's login can buy a tab or load a
// stored grant into the core, so every other login answers without a database
// read. World thread only.
void EnsureGuildBankAccessOnLogin(Player* player);

// Whether the rank may take items out of a bought tab: the core's view right plus a positive daily slot budget
// (`guild_bank_right.SlotPerDay`). Read and cached the same way as the deposit check.
bool RankMayWithdrawItems(uint32_t guildId, uint32_t rankId);

// The management gate, read from a cache so no bot tick touches the roster or the
// database: true when the guild has a real player member and the bots hold the
// shared bot rank. A bot in such a guild refuses to invite, promote, demote or
// remove (its rank would fight the roster the player owns). All-bot guilds manage
// themselves as before, and an unknown guild is not blocked.
bool BotRankBlocksManagement(uint32_t guildId);

// Recompute the cached management verdict after a roster change, ignoring the
// member whose row is still in memory while the core is removing it. World
// thread only (the guild hooks and the `.tb guildorder rank` command).
void RefreshBotRankManagement(uint32_t guildId, uint32_t excludeGuidLow);

// Warm the cached verdict for every guild that already exists. World thread
// only, once at startup: it moves no member.
void LoadBotRankManagementAtStartup();

// Forget the verdict of a guild that disbanded.
void ForgetBotRankManagement(uint32_t guildId);

// The GuildScript roster hooks that keep the verdict warm (add, remove, disband).
void AddScripts();

// The name of a guild rank by its id (guild_rank.rid); empty when unknown. Reads the characters database.
std::string RankName(uint32_t guildId, uint32_t rankId);

} // namespace guild_order_access
} // namespace tbhost
