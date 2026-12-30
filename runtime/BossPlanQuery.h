#pragma once

// What the bot AI asks about the boss plan of its group (the settings a player gave a boss in the addon or with `.bot tactics`).
// Defined in forever/src/host/TbHostBossPlanFight.cpp. Every answer is "no plan" at the price of one atomic read while nobody has
// stored one. World thread.

#include "ObjectGuid.h"

#include <cstdint>

class Group;
class Player;
class PlayerbotAI;
class Unit;

namespace TortoiseBots
{
namespace bossplan
{
// The plan's target for a damage dealer. `unit`: attack this one. `playerOrder`: the plan has a kill order, but a player's live order
// or mark comes first, so the default kill_first rows stay out of it too. Neither: the plan has nothing to say.
struct KillPick
{
    Unit* unit = nullptr;
    bool playerOrder = false;
};
KillPick PickKill(PlayerbotAI* ai, Player* bot);

// Whether an attack or focus order the bot-led run gives by itself is dropped for this bot, because the plan sends it to another unit.
bool OverridesRunOrder(PlayerbotAI* ai, Player* bot, ObjectGuid unit);

// Whether the plan refuses this area spell now.
bool BlocksSpell(PlayerbotAI* ai, std::uint32_t spellId);

// The crowd-control kinds (CcPermissionPolicy.h) the plan denies for a cast on `target` (null: no target yet).
std::uint32_t DeniedCc(PlayerbotAI* ai, Unit* target);

// Whether the fight's boss is held on a player's spot, so its fixed healer and ranged seats no longer fit.
bool SkipsSeats(Player* bot, std::uint32_t bossEntry);

// A raid mark a bot-led run set by itself is no player's order. `byRun` false forgets the note: a player marked the unit.
void NoteMark(Group* group, ObjectGuid unit, bool byRun);
bool IsRunMark(Group* group, ObjectGuid unit);

// The unit a real player's own raid icon packet put the group's skull on, while the skull is still there (empty: none).
// The run neither moves nor takes off that skull.
ObjectGuid PlayerSkull(Group* group);

// The bot's engine tick, before its own AI: a plan change takes hold at once.
void BeforeTick(Player* bot, PlayerbotAI* ai);
}
}
