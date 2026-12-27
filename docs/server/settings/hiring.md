---
id: server-settings-hiring
title: Mercenary Hiring & Recruiter Settings
category: server
summary: Hired companions, their fees, level, cap and PvP rules, and the AiPlayerbot.Hire* settings that control them.
tags: [config, hiring, mercenaries]
relates_to:
  - server-bot-pool
  - play-commands-roster-and-hiring
  - server-settings-party
---

# Mercenary Hiring & Recruiter Settings

A player hires a temporary companion at a `<Mercenary Hire>` recruiter in an inn. The companion is a new character on a hire account, levelled and geared to the request, and it joins the hirer's party. When the hire ends — the owner logs it out, the hirer leaves the party, the disconnect grace expires, or a battleground is entered — the character is deleted, so a hire never becomes a permanent bot. A hire sent away with `.bot logout` or `.bot remove`, or kicked, leaves alone: the other hires and a friend in the party stay. The dismissed character is deleted about two seconds later, once the database has settled the party's saved rows; with `CharacterDatabase.WorkerThreads` above 1 the deletion waits five seconds more. A hire that still sits in a party of other players is taken out of it as soon as that cannot break the party up, and in any case 24 hours after it was dismissed. Sending a hire away is leaving the party, and so is every other way a hire goes: logged out, kicked, or the disconnect grace running out while its owner is offline. The game itself ends a party or a raid when a member leaves and fewer than two of those who remain are online, for a hire as for any player. So a party of you, one friend and your hires ends when the last hire leaves while you or the friend is offline, and the one online is told that the group was disbanded. A third player online, or a hire of the friend's, keeps the party.

The player who hired a companion may trade with it (his own trade request, or `.bot trade`) and hand it items and gold; no other player may. The hire gives back only what it received or looted in service, and an item it has put on is bound to it. The gold it started with is never handed over or spent on anything bought; only its repairs, flights and training may use it.

The fast path, `.bot hire`, works anywhere only when `AiPlayerbot.HireAnywhere = 1`; by default the chat command points the player at a recruiter. See [Roster and character commands](../../play/commands/roster-and-hiring.md#hiring-a-companion) for the words.

At startup, the module clears core hire brokers that share a spot with its recruiters. This requires the module,
bot AI, and hiring to be enabled. The cleanup removes the loaded spawns and queues their deletion from the world
database. If either cleanup or the older SQL migration deleted the rows, they must be restored to bring back the
brokers. The older migration can still delete the rows on its first run, regardless of the module settings.

## Settings

Every key is `AiPlayerbot.*` in `aiplayerbot.conf`. The shipped file lists all of them with their defaults.

| Key | Default | What it does |
| :--- | :--- | :--- |
| `HireEnabled` | `1` | Master switch. `0` refuses every hire and every recruiter. |
| `HireMinAccountSecurity` | `0` | Minimum account security that may hire (0 = every player). |
| `HireMaxBotsPerPlayer` | `4` | Companions per player, including hires on the way. Raise it for raid hiring, up to 39. |
| `HireMaxLevelAboveHirer` | `0` | How far above the hirer a requested `level=<n>` may go (0 = never above). A GM is not limited by it. |
| `HireFreeMinSecurity` | `0` | Accounts at this security or above hire for free (0 = off). |
| `HireAnywhere` | `0` | `1` lets `.bot hire` work away from a recruiter. |
| `HireAllowPvP` | `0` | `1` lets companions enter battlegrounds; `0` makes queueing a warning and entering one end the hire. |
| `HireCrossFactionNeutralInns` | `0` | `1` lets neutral-inn recruiters hire the other faction (also needs the core's two-side group interaction). |
| `HireBaseCostCopper` | `15000` | Fee for the first companion at level 60, in copper (1.5g). |
| `HirePartyMult2/3/4` | `1.66 / 2.66 / 4.66` | Fee multipliers for the 2nd, 3rd and 4th live companion. |
| `HireDisconnectGracePeriod` | `300` | Seconds a companion waits while its hirer is offline before it is dismissed. |
| `HireGearTiersEnabled` | `1` | Offers the contract gear tiers at level 60. |
| `HireGearStartTier` | `0` | Tier every player starts with, before the unlock contracts (`0`..`7`). |
| `HireGearTierCostMultipliers` | `1,1.5,2,3,4,5,6,6` | Fee multiplier per gear tier 0..7. |
| `HireBagsByLevel` | `1` | `1`: bags are given once, when the bot is hired; they are not upgraded later. They go into the hire's empty bag slots only (at most one bag per slot over its life), sized for its level then, and no bag, whoever gave it, is ever replaced or taken away. A hunter's fourth bag is the quiver or ammo pouch that fits the weapon he is given, and it counts towards the four. `0` restores the old upkeep, which fills and grows a hire's bags on login and level-up; a restart applies the setting to new hires. Nothing leaves a hire (sale, trade, mail, auction, bank) unless the hire received it, from a player's trade or from its own loot; what we give it (gear, bags) stays with it, and so do the stocked supplies (ammunition, food, water, potions, reagents), even if a player handed it some, since stacks merge. A hired bot also keeps for good what he is stocked with or grants himself once he has it (supplies, fishing poles, rods and lures), so a player should not hand him such things. We give a hire no money; with the core's own start money set, a hire has it too. When a hire leaves, its character is deleted with everything it carries, including anything a player gave it; mail still waiting for it is lost too, except cash-on-delivery mail, which goes back to its sender. Nothing of ours returns to the hirer. Items a hire takes from a player's mail, loots, crafts or gets as a quest reward count as its own. The key is read at the server start: a change needs a restart and counts for bots hired after it. The gear audit swaps none of a hire's bags or quivers on its own (an order of the player to equip one still works), and a hunter's starter quiver or pouch is replaced at the hire when it is the wrong kind for his weapon or smaller than the level's. |
| `HireGearAllQuestsAvailable` | `0` | `1` offers every gear-tier unlock contract at once instead of the strict tier chain. Written to the quest table at world start and live after the next restart. |
| `HireRaidFlatCostCopper` | `10000` | Base fee per companion from the 5th onward, before the gear-tier multiplier. |

The fee is charged only after the character exists. A hire that fails later (the login, the party join) is undone and the fee returned, by mail if the hirer has already logged out.

A companion arrives with the field kit: class reagents, one healing potion (a mana potion and a dark rune for mana users), level-fitting food and drink, First Aid bandages, a thrown weapon for rogues and warriors, and the named combat items its kits can fire (a rogue's Thistle Tea at 60, an engineer's Sapper Charge, a tank's Stoneshield Potion, a Free Action Potion). The same bounded kit is topped up hourly while the hire lives. The automatic food service also feeds a hire, and an owner's own companion bot with a real-player master, so neither stops at the no-ration line.

Thrown weapons supplied by the hire's field kit are temporary, like its free ammunition. They cannot be sold, traded or mailed and disappear on logout or server restart. The restock skips a hire that already carries a thrown weapon.

## Raid hiring and field kit limits

- `.bot hire raid` fills a raid to the requested composition, within the companion cap and free raid slots. It needs
  `AiPlayerbot.HireAnywhere = 1` and `TortoiseBots.Raid.Enable = 1` if a raid is needed.
  See [Raid hiring](../../play/commands/roster-and-hiring.md#bot-hire-raid).
- Weapon oils, stones and poisons are not part of the companion field kit: `.bot maintenance` seeds them for owned bots, and the raid-consumables feature uses whatever a bot holds.
