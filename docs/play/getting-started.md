---
id: play-getting-started
title: Getting Started with TortoiseBots
category: play
summary: How to set up your client, log your own characters in as bots, order them around, and meet the free bots that live on a ForeverCore server.
tags: [getting-started, quickstart, roster, party, alts, addon]
relates_to:
  - play-commands-roster-and-hiring
  - play-commands-party-actions
  - play-commands-addon
  - play-dungeons-and-raids
  - server-settings-party
---

# Getting Started with TortoiseBots

TortoiseBots fills a **ForeverCore** realm with bots and lets you take some of them along: your own characters, or bots that live in the world and may join your party. This page gets your first party going.

## What you need

- A character to play. To use an alt as a bot, you also need another character on your account.
- A server that runs TortoiseBots **with the bot engine** and the module switched on (`TortoiseBots.Enable = 1`, on by default).
- The [TortoiseBotsForeverManager](commands/addon.md) addon in your client's `Interface/AddOns/` folder. Optional, but easier than typing commands. The download hint is off by default (`TortoiseBots.Player.AddonHint`). If enabled, it appears once per character without the addon, after 45 seconds by default (`TortoiseBots.Player.AddonHintDelay`).

Player orders are on by default (`TortoiseBots.Player.Commands = 1`). Players can still use `.bot version` and its aliases, `.bot features`, `.bot offers`, `.bot language` and `.bot raidchat` when orders are off.

## The kinds of bots

| Kind | What it is | How you get one | When you are done with it |
| :--- | :--- | :--- | :--- |
| **Free bot** (pool bot) | A bot that lives in the world: quests, grinds, loots, sells, trains. Pool bots are free bots that the server's pool logs in and out on a schedule. | You don't. One may join your group for a shared quest or fill your dungeon-fill request. | It carries on with its own life. |
| **Own alt** | A character on your own account, played by the server. | `.bot add <Name>` or the addon's roster. | `.bot logout <Name>` logs it out. |
| **Hired companion** | A temporary character on a hire account, levelled and geared to your request. | Use a `<Mercenary Hire>` recruiter in an inn, or type `.bot hire <class> ...` with `AiPlayerbot.HireAnywhere = 1`. | `.bot logout <Name>` ends the hire and deletes it; no fee is returned. |

A hired companion is deleted when you log it out, with no refund. Leaving your party also ends it.

An eligible pool bot in your guild can become a **guild bot** you or your guild’s officers can order. See [Guild bots](commands/roster-and-hiring.md#guild-bots).

## Who follows whom

| Kind of bot | Whom it follows | Whose orders it obeys | When the party leader changes | When its player leaves and comes back |
| :--- | :--- | :--- | :--- | :--- |
| **Own bot** | Its owner. | Its owner; eligible tactical orders. | It keeps following its owner. | It logs out at once. Add it again with `.bot add`; automatic return is off by default. |
| **Own bot whose owner has left the party** | A character on its owner's account in the party. Otherwise it waits in place for an order, defends itself and nearby party members, and can eat and buff itself. In a dungeon it tells the party it is waiting for its owner. | Its owner; eligible tactical orders. | It follows a character on its owner's account if present and waits otherwise. | As soon as its owner rejoins, it follows again. If the owner logs out, the bot logs out at once; add it again. |
| **Hired bot** | The player who hired it. | Its hirer; eligible tactical orders. | It keeps following its hirer. | It waits where it stands, 300 seconds by default. Back in time: it follows again. Otherwise it is dismissed and deleted. |
| **Free bot of the server** | Its own life. In a party: its master, otherwise the party leader. | Eligible tactical orders; its master's permitted whispers. | It keeps following its master; with no master, it follows the new leader. | It has no owner. A master who leaves the party: it leaves too and resumes its own life. A master who logs out: it waits the grace, then logs out (back in time, follows again). |

Tactical orders are the party actions such as follow, stay, attack, flee, guard, repair and rest: the owner or hirer, the bot's master, its commander, the real player leading its party, and (by whisper or party chat) a party member may give them. Other orders need the owner, hirer or a GameMaster. A GameMaster can order every bot. A bot that becomes party leader hands the lead to its owner or the first real player in the party. A hired companion is dismissed when its hirer leaves the party, and when it leaves the party.

## Your first party

| Step | With the addon | With chat commands |
| :--- | :--- | :--- |
| 1. Log in your alt | Log in the alt from the roster | `.bot add <Name>` |
| 2. See it | roster list | `.bot who` |
| 3. Bring it to you | **Summon** | `.bot summon <Name>` |
| 4. Give an order | party action buttons | `.bot follow <Name>`, `.bot stay <Name>`, `.bot attack <Name>`, `.bot flee <Name>` |
| 5. Log it out later | **Logout** | `.bot logout <Name>` |

- `.bot follow <Name>` orders one bot. `.bot action follow` orders the bots you may order: the bot you have selected, or your party's bots when no bot is selected.
- The bot joins your party when it logs in.
- By default you can log in four of your own characters as bots (`TortoiseBots.Player.MaxBots`). A server can raise the limit to 39 and must enable raids to fit more than four bots in your group. A character already online cannot be logged in again as a bot.
- Want to play the alt yourself? Log into it from the character screen; the bot session ends by itself.
- `.bot stats` shows the fleet in one line; `.bot stats <Name>` shows one bot's level, class, health, mana, money, zone and whether it follows, stays or is free.
- `.bot summon <Name>` brings a bot to safe ground in your sight. Combat normally blocks the summon, although a bot fighting alone outdoors may qualify after a wait. Summon and revive track separate waits using the same setting (`AiPlayerbot.OwnedBotSummonCooldown`, 300 seconds by default). The reply tells you why a summon failed. See [Summon](commands/roster-and-hiring.md#summon) for the combat, travel and instance rules.
- Invite a bot to your party from the game client. A bot that accepts follows you. With `AiPlayerbot.OwnedBotSummonWhenGroup = 1` it is summoned to you on the accept when it stands farther than sight range on your map. A warlock's Ritual of Summoning, or a meeting stone or innkeeper used with a bot of yours selected, also brings the bot to you (or you to a bot standing at a stone); see [Summon](commands/roster-and-hiring.md#being-invited-and-summoned-by-the-game).
- A dead bot is raised where its body or ghost is with `.bot revive <Name>` (or `.bot revive all`); add `here` to ask the bot to come to you as well. With `here`, an active summon wait blocks the raise too. You must be alive, and both of you must be out of combat.
- To travel the other way, `.bot goto <Name>` takes you to one of your own bots when the server enables `AiPlayerbot.PlayerGotoOwnBot` (off by default), with its own wait and fee and the same instance rules. Both default to zero (`AiPlayerbot.PlayerGotoOwnBotCooldown` and `AiPlayerbot.PlayerGotoOwnBotCostCopper`). See [Go to](commands/roster-and-hiring.md#go-to).

`.bot help` shows command syntax and what each command does, including commands that need a server switch. For example: `add`, `logout`, `who`, `stats`, `summon`, `revive`, `goto`, `follow`, `stay`, `attack`, `flee`, `maintenance`, `autogear`, `totem`, `behavior`, `blessing`, `choice`, `service`, `lfg`, `version`, `features`, `hire`, `dungeon` and `run`. The full list is in [Player commands](commands/README.md).

## Ordering bots in the field

Use the addon’s party action buttons or type `.bot action` followed by an order below. `.bot follow <Name>` orders one bot. `.bot action follow` orders the selected bot or the eligible bots in your party. Select an enemy for attack, pull or interrupt.

| What you want | Intent | What the bot does |
| :--- | :--- | :--- |
| Attack your target | `attack` | Attacks the unit you have selected. |
| Pull a pack | `pull` (optionally seconds, `ranged` or `body`) | The tank pulls and brings the pack to the group. |
| Pull around a corner | `pullback` | The tank pulls from range and runs back to your spot. |
| Stop a pull | `end pull` | Cancels the pull. |
| Stop moving | `stay` | Holds position. |
| Follow again | `follow` | Follows you in formation. |
| Come here | `come`, `hold`, `comestay` | Walks to your spot. |
| Flee | `flee` | Runs from the fight. |
| Guard | `guard` | Guards the spot. |
| Interrupt | `interrupt` | Picks a party member who can interrupt and sends it. |
| Focus a target | `focus skull` | Marks the target Skull and sends the party at it. |
| Clear a CC mark | `cc clear` | Clears the bot's crowd-control mark. |
| Train, rest, repair or sell | `learn`, `rest`, `drink`, `eat`, `repair`, `sell` | Trains, eats or drinks, repairs gear, or sells items. Training, repair and selling need the right NPC. |
| Release | `release` | Releases the bot's spirit. |

Other party orders — `cc <mark>`, `aoe`, `auto cc`, `sap`, `loot`, `corpse run`, `trade`, `use`, `ready`, `raid ...` — work too; see [Party Actions](commands/party-actions.md).

## Free bots and the pool

A fresh install is populated: the module (`TortoiseBots.Enable = 1`), the pool (`TortoiseBots.Pool.Enable = 1`), the dungeon-finder fill (`AiPlayerbot.RandomBotLftEnabled = 1`) and the battleground fill (`TortoiseBots.Bg.Enable = 1`) ship on, so pool bots are created and logged in on the first start. To tune or quiet it:

1. An admin can use `.tb pool create <n>` to make pool characters ahead of time. The pool can also create its own characters as needed, up to 50 by default (`TortoiseBots.Pool.MaxCharacters`).
2. `.tb pool start` keeps `TortoiseBots.Pool.TargetOnline` bots online (20 by default). An admin can use `.tb pool population low` or `.tb pool population high` to change the target to 10 or 50 by default (`TortoiseBots.Pool.PopulationLow` and `TortoiseBots.Pool.PopulationHigh`).
3. Turn any service off: `TortoiseBots.Pool.Enable = 0` stops the pool, `TortoiseBots.Bg.Enable = 0` stops the battleground fill, and `TortoiseBots.Enable = 0` stops the module.

Free bots quest, grind, loot, vendor, repair, train, run capital errands, fish, disenchant and may take a guild invite. The full list is in [What bots can do](features.md) and [Bot pool](../server/bot-pool.md).

## Guilds

A free bot may accept `/ginvite` from your guild when it has no guild (`TortoiseBots.World.Guilds = 1`, on by default). A pool bot in your party, or your hire, accepts `/ginvite` only from you (a hire only into your own guild), when you are in that guild, on its side and the guild is below 1000 members. Anyone else's invite, a party member's included, is declined at once. It keeps living its own life. Give it [guild orders](guild-orders.md) in the add-on if your guild rank allows you to edit officer notes. GameMasters can use `.tb`. The bot can farm, craft or enchant, and can buy items if the server enables player Buy orders. You can also mail an item to a guild enchanter to disenchant.

If the server enables `TortoiseBots.World.GuildAcceptPlayers` (off by default), you can ask a member of a bot-run guild for an invite. Whisper `ginv`, `invite me` or `can i join` to the bot. The guild needs room, and you must meet the level requirement (10 by default in `TortoiseBots.World.GuildAcceptPlayers.MinLevel`).

A wandering pool bot that joins your guild becomes a guild bot. You can order it with `.bot` commands if you recruited it
or your guild rank lets you edit officer notes.

## Levelling, spells and gear

| | Own alt | Free bot / pool bot |
| :--- | :--- | :--- |
| **Class spells** | Learned free on login and every level-up (`TortoiseBots.AutoLearnOnLevel`) | Learned free on login and every level-up |
| **Talents** | Spent automatically on a premade build (`TortoiseBots.AutoTalentsOnLevel`) | Spent automatically on a premade build; the builds are the level-60 picks of Forever players for each spec |
| **Professions** | Not granted automatically | Two professions, First Aid and Cooking at level 5 (`TortoiseBots.AutoProfessions`) |
| **Tools and food** | No automatic tools. A companion with a real-player master gets level-fitting food and water (`TortoiseBots.AutoFood`). You can also trade it rations, or a mage bot can conjure water with `.bot service <mage> conjure water`; [maintenance](commands/roster-and-hiring.md#maintenance) only if the server owner enables it. | Gathering/crafting tools and level-fitting food and water (`TortoiseBots.AutoTools`, `TortoiseBots.AutoFood`) |
| **Gear** | What you give it; it also equips upgrades it loots | Loot, quest rewards, one spawn kit at the rolled start level (level 5+) and looted upgrades (`AiPlayerbot.AutoEquipUpgradeLoot`). Generated level-up gear is off by default (`AiPlayerbot.PoolGearTopUpOnLevel`) |
| **Mounts** | Yours to buy | Given riding 75 and a slow mount at 40, riding 150 and an epic at 60 (`AiPlayerbot.LevelUpMounts`); with the switch off it buys both from its race's capital vendors |
| **Loot rolls** | Rolls with the group | Rolls with the group |

The server picks a new pool bot’s starting level between 5 and 60 by default (`AiPlayerbot.RandomBotStartLevelMin` and `AiPlayerbot.RandomBotStartLevelMax`). Pool bots then gain levels by playing.

The bot engine does not use Turtle-only custom spells, races or content.

## Building a balanced 5-man party

Bots tank, heal and deal damage on their own from their talents. Change one with `.bot role <Name> healer` (or `tank`, `dps`, `clear` or a class spec word such as `holy` or `bear`). The owner of a bot, a hire's hirer, a guild bot controller or a GameMaster can change it. Use `self` for your own character.

One tank, one healer, one melee damage dealer and two ranged damage dealers:

| Role | Good picks | What they bring |
| :--- | :--- | :--- |
| **Tank** | Protection Warrior, Bear Druid, Protection Paladin | Holds threat and interrupts. A Protection Paladin can taunt with Judgement of Fury once it learns Seal of Fury. |
| **Healer** | Holy Priest, Restoration Shaman, Holy Paladin, Restoration Druid | Healing and dispels |
| **Melee DPS** | Combat or Assassination Rogue, Fury Warrior, Cat Druid | Burst, interrupts |
| **Ranged DPS** (2) | Frost or Fire Mage, Marksmanship Hunter, Affliction Warlock | Polymorph, Freezing Trap, Banish, conjured food and water |

## Where next

- [Dungeon & Raid Tactics](dungeons-and-raids.md): pulling, crowd control, wipes, loot.
- [What Bots Can Do](features.md): every feature and whether it is on.
- [Party Action Commands](commands/party-actions.md) and [Whisper Commands](commands/whispers.md): every order.
- [Known Limitations](known-limitations.md): what does not work yet.
- [Glossary](glossary.md): the abbreviations and terms used in these pages.
