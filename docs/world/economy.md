---
id: world-economy
title: Economy & auction house
category: world
summary: How bots earn gold, sell loot, repair gear, and trade on the living auction house.
tags: [world, economy, auction-house, vendors, gold, repair]
relates_to:
  - world-living-world
  - server-settings-economy
  - server-admin-commands
---

# Economy & auction house

See [Economy & auction house settings](../server/settings/economy.md) for server controls.

## Earning gold and gear

A new pool bot rolls a starting level on its first login.
It receives a one-time purse if it has no money. The
[default purse curve](../server/settings/economy.md#aiplayerbotpoolstartingpursecurve)
is 0 gold at level 1, 2 at 10, 8 at 20, 25 at 30, 60 at 40, 120 at 50 and 220 at 60.
Values between those levels are interpolated, with a
[random spread](../server/settings/economy.md#aiplayerbotpoolstartingpursespreadpercent) of plus or minus 50%.
The spawn gear kit is on by default and starts at level 5.

Pool bots earn more gold from quests, kills and sales. An optional
[gold top-up](../server/settings/economy.md#aiplayerbotpoolmoneytopup) helps broke pool bots pay for training
when they level up. It ships off, as does the optional
[gear top-up](../server/settings/economy.md#aiplayerbotpoolgeartopuponlevel) for empty or outdated slots.
Pool bots wear gear they loot, craft, buy or receive. Players can also use autogear on eligible characters.

Bots list goods from creature drops, quest rewards, gathering, crafting and limited-stock vendors.

[Extra green and blue drops](../server/settings/economy.md#aiplayerbotbotlootrateuncommon--botlootraterare)
apply to masterless pool bots' own kills. Both rates ship at 1.0, so they add no extra drops.
Automatic food, water and tools are on by default. Free and pool bots, hired companions and owned companions
with a real-player master get level-appropriate rations and tools for the professions they know. Eligible bots
can receive free ammunition. Bots can buy, loot or craft ammunition, reagents and materials.

## Vendor sales and repairs

- **Batch sales.** From level 5, the default
  [batch thresholds](../server/settings/economy.md#aiplayerbotvendorbatchmincount--vendorbatchminbagspace)
  are 8 sellable items and 60% full bags. Below level 5 they are
  [3 items and 25%](../server/settings/economy.md#aiplayerbotlowlevelvendorbatchmincount--lowlevelvendorbatchminbagspace).
  Masterless pool bots below level 5 can travel up to
  [600 yards](../server/settings/economy.md#aiplayerbotlowlevelvendormaxdistance) to reach a vendor.
- **Other reasons to sell.** Bots can make a trip if selling covers the shortfall for the next trainable spell rank.
  At 85% bag fill, sellable stock is also a reason to visit a nearby vendor.
- **Repair trips.** The usual thresholds are below 30% overall durability or below 10% on any equipped item.
- **Vendor purchases.** Bots may buy limited stock to resell. A vendor visit allows one purchase per nonstackable
  item and up to 10 purchases per stackable item. Bots can refill ammunition before it runs out.
- **Mount travel.** The [mount distance factor](../server/settings/economy.md#aiplayerbotmountbreakevenfactor)
  is 1.5 by default. With a three-second cast, the break-even distance is about 53 yards for a 60% mount
  and 32 yards for a 100% mount. A factor of 0 removes this distance threshold.

### Protected items and bag cleanup

<a id="protected-inventory-items--cleanup-order-in-detail"></a>

Bots usually keep supplies they can use, such as food, bandages, potions, reagents and matching ammunition.
They sell grey junk and other stock they no longer need.

At 90% bag fill, a free bot can make room by throwing out useless items first.
If it needs gold, it keeps stock it can sell and may discard quest items if it has nothing to sell.
Cheap grey junk goes before profession supplies and consumables.

## Living Auction House

- **Free pool bots sell and buy by default.** They sell their own surplus and buy gear with their own gold.
  The market needs the world auction switch and [free-bot sales](../server/settings/economy.md#aiplayerbotahmarketenabled).
  [Free-bot buying](../server/settings/economy.md#aiplayerbotahmarketbuyer) has an additional switch.
- **The offline seller is enabled in the module by default.** It stocks the houses through dedicated characters
  that stay offline. It stays idle if either switch for the built-in auction bot is on.
  The [settings guide](../server/settings/economy.md#aiplayerbotahbotenabled) lists the built-in bot as on in the
  bundled realm preset.
- **The offline buyer ships off.** [`AiPlayerbot.AhBot.Buyer.Enabled`](../server/settings/economy.md#aiplayerbotahbotbuyerenabled)
  ships at `0`. When enabled, it uses the same seller characters to buy players' listings. It needs the offline
  seller service enabled and the built-in auction bot off.

### Free pool bots

The market runs with online bots. The [market pass](../server/settings/economy.md#aiplayerbotahmarketinterval)
runs every 60 seconds by default. A free bot with stock can post when it is at a faction auctioneer.
The seller pass can move it to a same-map auctioneer on its current trip. It can also move the bot
to the nearest faction auctioneer within 300 yards in its zone. The bot can walk to one within 500 yards in its zone.
After a move, it waits at the house for a later seller pass to post.

Bots can also plan their own trips to a same-map faction house.
After choosing a trip, a bot waits 10 minutes before requesting another.
A bot can plan a selling trip from level 5 if it can pay the deposit on its stock.
From level 10, it can plan a buying trip if it has at least 5 gold spare and needs better gear.

- Only a free, idle, ungrouped, alive bot on an open-world map, already within interact range of a faction auctioneer, can buy. Buying uses the ordinary travel errand.
- Each market pass selects up to `AiPlayerbot.AhMarketBatchSize` buyers; each rolls `AiPlayerbot.AhMarketChanceBuy` percent. A selected buyer scans one page of the house, rotating through pages.
- Candidates are weapons and armour the bot can equip now (effective required level and proficiency), uncommon quality or better, item level no higher than its level plus [`AiPlayerbot.AhMarketBuyMaxItemLevelAboveLevel`](../server/settings/economy.md#aiplayerbotahmarketbuymaxitemlevelabovelevel) (default 5) and within the global `AiPlayerbot.RandomGearMaxLevel` cap, not PvP or raid gear, and an upgrade for its class/role and slot (an empty slot, or clearly better than the worn piece); its own and its account's listings are skipped.
- The price ceiling is the highest of three times the item's unit value, four times the vendor buy price and ten times the vendor sell price, or one gold if none is available. [`AiPlayerbot.AhMarketMaxSpendPercent`](../server/settings/economy.md#aiplayerbotahmarketmaxspendpercent) (default 25 % of current gold) and [`AiPlayerbot.AhMarketMaxSpendPerBot`](../server/settings/economy.md#aiplayerbotahmarketmaxspendperbot) bound a single purchase.
- The buyer filters each item id it reaches on the page. It stops the scan at [`AiPlayerbot.AhMarketMaxOperations`](../server/settings/economy.md#aiplayerbotahmarketmaxoperations) probes, at [`AiPlayerbot.AhMarketBudgetUs`](../server/settings/economy.md#aiplayerbotahmarketbudgetus) microseconds, or after eight candidates on the page.
- A bought upgrade equips at once and logs `[W8] ah-market-buy bot=... item=... price=... slot=... old_ilvl=...->...`.

The [sell blacklist](../server/settings/economy.md#aiplayerbotahsellblacklist) blocks specific items from the
free-bot market. The offline seller skips goods that any vendor stocks without a limit.

### Offline seller and buyer

The seller targets 300 listings per active house by default.
It adds up to three listings of one item per house, or up to one while someone else lists the same item.
It can remove listings without bids shortly before they expire.

The seller works in [small steps](../server/settings/economy.md#aiplayerbotahbottickbudgetus) across server updates.
After a restart, the seller continues its unfinished sell round from the saved count.
When the seller cancels a listing with a bid, it mails the bidder a refund as part of the cancellation.
The seller clears listings left by deleted seller characters when it can remove them safely.
The offline buyer uses a fair price for each item and checks the listing against the database before a buyout or bid.
The offline buyer skips the last three minutes of a listing and only bids against players if [bidding is on][bidding].

[bidding]: ../server/settings/economy.md#aiplayerbotahbotbuyerbidagainstplayers

## Market administration

The auction house uses in-game mail for payments and refunds.
The server log records free-bot market passes and buyer scans.
`.tb ahbot status` shows offline seller and buyer activity.
Use `.tb ahbot reload` to reread settings, `.tb ahbot empty` to clear seller listings,
or `.tb ahbot update` to request a round.
