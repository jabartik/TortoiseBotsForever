// Guarded free ammunition outside a dungeon run (host/TbFreeAmmo.cpp): the item cheat, starter rounds at login and the
// maintenance kit. Every free stack is its own new stack made through the run-item guard (host/run/TbRunGiveItems.cpp);
// no code changes a stack the guard did not create. A player's own character (owned alt, autonomous alt, real player)
// gets nothing from the item cheat.
#pragma once

#include "runtime/RunGivenItemRegistry.h"

#include <cstdint>

class Item;
class Player;

namespace TortoiseBots
{
namespace freeammo
{
// True: a player's own character (an owned `.bot add` alt, an autonomous alt, or a real player's session).
bool IsOwnCharacter(Player* bot);

// True: a bot that may hold guarded free ammunition (hired, pool or free), never a player's own character.
bool MayHoldGuardedAmmo(Player* bot);

// Give a new guarded stack of `itemId` (count clamped to a stack) through GiveRunItem; 0 when there is no room.
std::uint64_t GiveGuardedAmmo(Player* bot, std::uint32_t itemId, std::uint32_t count, RunGivenItems::Kind kind);

// Equip an existing thrown weapon on a hire whose ranged slot is empty.
bool CanEquipHireThrown(Player* bot, Item* item);
void EquipHireThrown(Player* bot, std::uint64_t itemGuid);

bool HasStarterThrownRefusal(Player* bot);

// Give a hire one guarded starter thrown weapon directly into an empty ranged slot or into the bags.
bool GiveStarterThrown(Player* bot, std::uint32_t itemId);

// One log line per bot per minute: no room for a new guarded stack, so no free ammunition.
void NoteNoAmmoRoom(Player* bot, char const* why);

// The item cheat's projectile ammunition: a guarded CheatAmmo stack of the bot's own, topped up only while it is the
// guard's; nothing for an own character and nothing while the party rule serves the bot.
void RefillCheatAmmo(Player* bot);

// The item cheat's thrown weapon for a rogue or warrior: guarded, equipped when the ranged slot is free. An equipped
// thrown weapon already counts as ammunition.
void EnsureCheatThrown(Player* bot);

// The `.bot maintenance` kit's ammunition and thrown weapon (own character allowed): guarded stacks.
bool GiveMaintenanceAmmo(Player* bot);
bool GiveMaintenanceThrown(Player* bot);
}
}
