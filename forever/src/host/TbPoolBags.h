#pragma once

// The four bag slots of pool bots and hired companions, and the empty ones of an owner's bot under `.tb gearup`.
//
// Baseline (owner's contract): every bag slot is filled, a plain bag holds
// sixteen slots or more, a hunter's one ammo slot holds the quiver/ammo pouch
// that matches its ranged weapon, and a bag is upgraded when the bot's level
// unlocks a bigger one. The pure picker is runtime/PoolBagPolicy.h; this is the
// live half. The upkeep touches pool bots and hired companions only: never a real
// player's bags. An owned alt gets bags from FillEmptySlots alone, on an admin's order.

#include <cstdint>
#include <vector>

#include "runtime/policy/hire/HireBagPolicy.h"
#include "runtime/policy/hire/HireTradePolicy.h"

class Item;
class Player;
class WorldPacket;
class WorldSession;

namespace TortoiseBots
{
namespace poolbags
{

// The item cache (plain bags and ammo bags from the loaded item store). Built
// once at world start; Sync builds it lazily if the store was not ready then.
void BuildCatalog();

// Fills and upgrades the bot's bag slots. Returns how many items were
// equipped. `why` labels the log line ("login", "level", "audit").
std::uint32_t Sync(Player* bot, char const* why);

// `.tb gearup` on a player's own bot (never a pool bot or a hire): a bound plain bag of its level into each EMPTY bag
// slot. No bag is swapped, emptied or destroyed. Returns how many bags were put on.
std::uint32_t FillEmptySlots(Player* bot);

// Binds everything a freshly provisioned HIRE holds to it (saved with the character), a second lock the core enforces
// (#1314). Nothing for a bot that is not a hire.
void BindHireInventory(Player* bot);

// The one question asked at every way an item leaves a bot (sale, trade, mail, auction, bank): may it? No for a
// guarded free stack (the run-item registry or the core's loot mark), and no for a hire's kit item: a hire gives away
// only what it RECEIVED (NoteHireReceived: a player's trade, its own loot), never what we stock for it. See
// HireBagPolicy.h.
bool HireItemMayLeave(Player* bot, Item* item);
inline constexpr char kKitItemRefusal[] = "That item is part of my kit and must stay with me.";
void NoteHireReceived(Player* bot, Item* item);
// The same question for money, asked by the trade and by every purchase: a hire hands over or buys with only what is above
// the purse it began with (HireTradePolicy.h). Always yes for a bot that is not a hire.
bool HireMoneyMayLeave(Player* bot, std::uint64_t copper);
// PlayerScript::OnMoneyChanged, before the change applies: only what the server charges inside a HireServiceCharge, or
// as a later flight leg's fare, lowers the protected start money.
void NoteHireMoneyChange(Player* bot, std::int64_t amount);
std::uint64_t LegFare(Player* bot);
// An item bought back is the hire's own purchase: it is not "received" any more, and neither is a held stack it merged
// into. `before` is HeldStacks of the entry, taken before the buyback.
std::vector<hirebags::HeldStack> HeldStacks(Player* bot, std::uint32_t entry);
void NoteHireBoughtBack(Player* bot, std::uint64_t itemGuidCounter, std::uint32_t entry,
    std::vector<hirebags::HeldStack> const& before);

// While one lives, what the server charges `bot` is a service: a repair, a flight, a trainer's fee.
class HireServiceCharge
{
public:
    explicit HireServiceCharge(Player const* bot);
    ~HireServiceCharge();
    HireServiceCharge(HireServiceCharge const&) = delete;
    HireServiceCharge& operator=(HireServiceCharge const&) = delete;

private:
    Player const* _outer;
};
void NoteHireReceivedEntry(Player* bot, std::uint32_t entry);   // every stack of an entry (a quest reward)

// ServerScript::OnPacketReceive (world thread, right before the core's handler): a real player's CMSG_MASTER_LOOT_ITEM to a
// hire. The core stores the item without a hook, so this remembers the hire's item guids of the entry; TickMasterGives, at
// the next world update, notes the new guids as received when they are as many as the loot slots taken (#1314). The packet is only read.
void OnMasterLootPacket(WorldSession* session, WorldPacket const& packet);
void TickMasterGives();

} // namespace poolbags
} // namespace TortoiseBots
