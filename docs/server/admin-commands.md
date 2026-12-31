---
id: server-admin-commands
title: Administrator & GM Commands
category: server
summary: The GameMaster and server-console commands of the ForeverCore build, covering pool, dungeon fill, battlegrounds, guild orders, runs and diagnostics.
tags: [admin, gm, commands, bot-pool, diagnostics]
relates_to:
  - server-bot-pool
  - server-configuration
  - server-dashboard
  - server-run-trace
---

# Administrator & GM Commands

This is the server reference for `.tb`. See [What bots can do](../play/features.md) for player commands.

The module registers `.tb` commands, including `.tb status` and `.tb version`, which answer even when the module is disabled in the config. Commands that need the bot engine refuse when the module was built with `TORTOISEBOTS_SLICE1=OFF`, naming the missing engine: the command-channel commands answer `error code=engine-not-built`, and a human-facing one says so in its own words (`.tb addonhint` answers `TortoiseBots: addonhint: the engine is not built in (this build has no add-on channel).`).

## Permissions

Except where noted, the command table requires the GameMaster permission and allows the server console.
A form that uses your own character, group or selection needs an in-game caller.

| Commands | Who may run them |
| :--- | :--- |
| Player access | Non-GM players may give tactical `.tb order` commands to bots they own, hire, master or command, or whose party they lead, subject to the target's normal scope. On an unowned bot, the party leader, master or commander can also give other orders and set the role. On an owned bot, those actions require the owner, hirer, guild controller or a GameMaster. Players can also use `.tb master`, `.tb lfg` (self), `.tb party` (read-out), `.tb pet <bot> order` and `.tb los` within their usual scopes. |
| `.tb create`, `.tb pool create` | The account-create permission (the same right `.account create` needs). |
| `.tb pool prune confirm` | The account-delete permission (the same right `.account delete` needs). `.tb pool prune` alone is a dry run and needs only GM. |
| `.tb pool purge confirm` | The account-delete permission (the same right `.account delete` needs). `.tb pool purge` alone is a read-only preview and needs only GM. |
| `.tb blessing`, `.tb lootlog`, `.tb text` | GameMaster in game only. |

Answers are one line per result, prefixed `TortoiseBots:`. A refusal carries a short code, for example `TortoiseBots: run: refused no-bot: ...`.

## The bot pool

The pool owns its own accounts (`TBPOOL0001` ...) and characters. See [Managing the bot pool](bot-pool.md) for the registry and reset.

| Command | What it does |
| :--- | :--- |
| `.tb pool create <n>` | Create up to `n` new pool characters, one at a time at `TortoiseBots.Pool.CreatePerMinute` and never past `TortoiseBots.Pool.MaxCharacters`. Needs `TortoiseBots.Pool.Enable = 1`. The requested count must be 1 to 999999. |
| `.tb pool prune` | Preview which failed rows, accounts and characters would be removed. Leaves registry rows and tables untouched. |
| `.tb pool prune confirm` | Remove them after re-checking the database. Requires the account-delete permission. |
| `.tb pool purge` | Read-only preview of retiring the pool: how many pool characters a purge would delete, how many characters on the pool's accounts it would keep, and every fact that blocks it (a guild-claimed bot, an auction listing, guild gold, a player session, a `.tb pool create` job still running, a database read that did not answer). |
| `.tb pool purge confirm` | Delete every ready pool character, one per world tick, after checking the same facts again. Accounts, hired companions, auction-house sellers, player characters and every character that is not a pool character stay. Records no new pool generation and refills nothing; the pool stays paused across restarts until `.tb pool start`. Requires the account-delete permission. |
| `.tb pool pairs fix [dry]` | List pool bots whose race/class pair Forever does not offer, with counts per pair and the total. `fix` deletes and re-creates the eligible bots with valid pairs, one per world tick, using the reset's safety checks; guild-claimed, hired, mastered/owned, guilded and player-grouped bots are skipped and logged with the reason. `fix dry` changes nothing. Needs the account-delete permission for `fix`. |
| `.tb pool purse fix [dry]` | Clamp every ready pool bot's carried gold to the upper bound of its level's starting-purse curve (`AiPlayerbot.PoolStartingPurseCurve` with `AiPlayerbot.PoolStartingPurseSpreadPercent`). `fix` writes the new balances (online bots at once, offline bots in the characters table) and logs each bot and the total removed; `fix dry` only prints the proposed changes. Guild-claimed, hired, owned, bound and auction-house system characters are skipped. |
| `.tb pool start` | Start the login scheduler (also restarts one that is draining, and clears the pause a purge left). |
| `.tb pool stop` | Drain every pool bot, at five logouts per second. A bot in a running battleground is held until its match ends or `TortoiseBots.Bg.MaxMinutes`. |
| `.tb pool status` | One status block: scheduler state and target, online bots and factions, pool size, returns due, battleground holds, logins in the last minute, the drain queue, the last pass cost, and the reset line `reset=... phase=... targets=... applied=...`. With the day rhythm on it adds `rhythm=on hour=03 pct=30 goal=12 effective=12 walking=0`: the server-local hour (or the pinned one), the curve's percent, the curve's goal, the effective target the pass plans with, and the bots walking out. |
| `.tb pool population <0-5000\|low\|high>` | Change the online target for this run. `low`/`high` use `TortoiseBots.Pool.PopulationLow` (10) and `PopulationHigh` (50). `.reload config` restores `TargetOnline`. With the day rhythm on this is the day's peak; the effective target follows the curve. |
| `.tb pool rhythm` | The day rhythm's status fragment: the hour, the curve's percent, the goal, the effective target and the bots walking out. With `AiPlayerbot.WorldDayRhythm = 0` it answers that the rhythm is off and fails. |
| `.tb pool rhythm hour <0-23\|off>` | Pin the curve's hour in memory (the switch for a live check): `hour 3` pins the night's goal even at noon, and the effective target ramps down to it at `RampPerMinute`. `off` unpins; `.reload config` clears it too. |

`.tb pool status` adds `capped by accounts: N` when the target is above the accounts the pool can still use (one session per account; a bound bot keeps its account).

## The auction-house seller

The offline seller stocks the neutral, alliance and horde auction houses on its own account. It is on by default (`AiPlayerbot.AhBot.Enabled = 1`); see [Economy & auction house settings](settings/economy.md#aiplayerbotahbotenabled). A GameMaster can also use the player-facing `.bot ah ...` (alias `.bot ahbot`) with the same four verbs.

| Command | What it does |
| :--- | :--- |
| `.tb ahbot status` | Shows the seller as on, off, stopped, or busy, with the reason in `seller-stopped=[...]` for off or stopped and `seller-busy=[...]` for busy. It also shows whether the core's own auction bot is configured, the seller account and its characters, the item pool, each house's listings against its target, pending sell and buy work, the seller counters, the buyer's `Buyer=`/`Bought=`/`Bids=`/`SkippedBid=`/`SkippedPrice=`/`Spent=` counters (`Bids=` counts committed offline bids, `SkippedBid=` counts listings the configuration refused to bid on), and `buyer-stopped=` with why the buyer may not buy (`no` when it may). |
| `.tb ahbot reload` | Re-reads the `AiPlayerbot.AhBot.*` keys, rebuilds the item pool and prices, and re-reads the seller characters. |
| `.tb ahbot empty` | Removes seller listings across the houses and refunds bids by mail. If earlier writes prevent removal, a busy seller gives the reason and asks you to try again in a minute. An off or stopped seller says `AH bot did not remove anything: <reason>.` The command can remove listings with the seller switched off once earlier writes have settled. |
| `.tb ahbot update` | Runs the expiry sweep and one sell and buy cycle now. |

The switch `AiPlayerbot.AhBot.Enabled = 0` stops new work: existing listings stay and expire on their own. The buyer is a separate switch, `AiPlayerbot.AhBot.Buyer.Enabled` (default 0), documented in [Economy & auction house settings](settings/economy.md#aiplayerbotahbotbuyerenabled).

## Test characters

| Command | What it does |
| :--- | :--- |
| `.tb create <account> <name> <race id> <class id> [0\|1]` | Create a level 1 character on a pool account, or on an account named in `TortoiseBots.Create.TestAccounts`. Gender defaults to 0. A real player's account is refused. |
| `.tb login <character> [<master>\|free]` | Log a character in as a bot. With no master named in game it uses the caller; `free` makes it a masterless bot that plays on its own. |
| `.tb logout <character>` | Log a bot out. |
| `.tb free <bot> on\|off` | Let a logged-in masterless bot play on its own, or make it stand still. |
| `.tb group <bot> <leader>` / `.tb ungroup <bot>` | Put a bot in a group, or take it out. |
| `.tb master <bot\|party [leader]> <commander\|none> [#token]` | Bind a bot or a party to a commander. Changing the master of an owned bot requires the owner, hirer, guild controller or a GameMaster. A run needs the party bound first. |
| `.tb engine <bot> on\|off` | Turn the bot engine on for one bot or switch it to basic follow and assist. |
| `.tb layout <leader> [#token]` | Arrange the named raid into subgroups by role and class. Requires an online tank. |

## Party and fight commands

| Command | What it does |
| :--- | :--- |
| `.tb order <bot\|party [leader]> <verb> [arg] [#token]` | Tactical orders include `follow`, `stay`, `come`, `attack`, `pull`, `endpull`, `hold`, `free`, `assist`, `interrupt`, `loot` and `repair`. On an owned bot, orders such as `co`, `nc`, `sell`, `buy`, `train`, `mail`, `craft` and `ah` require the owner, hirer, guild controller or a GameMaster. |
| `.tb party <leader> [<member> ...] [#token]` | Show the party roster, or form a party when members are named. A bot-only party formed here stays together without `.tb master` (skipped by the orphaned-party sweep until disbanded or a real player joins or leaves); a free bot leader keeps leading it. |
| `.tb cmd <verb> [arguments] [#token]` | The bound commander's order surface: tactical orders, tasks (`loot`, `open`, `use`, `gossip`, `state`, `lootmethod`), and `place`/`rally`/`fall back`. Requires an in-game caller with a commander binding. |
| `.tb commander status [<commander>] [#token]` | Show the bound commander cards, their bots and their state. |
| `.tb cc <bot> <mark> <unit guid\|target> [family] [#token]` / `.tb cc <bot> clear [<mark> <unit guid>] [#token]` | Give one bot a crowd-control mark or clear it. The `target` spelling uses your in-game selection. |
| `.tb cc <bot\|party [leader]> [class] <list\|allow <family>...\|deny <family>...> [#token]` | Show or set the crowd-control permission for one or more spell families. Naming a class alone lists its permissions. |
| `.tb strategy <bot\|role:<tank\|healer\|dps>> <co\|nc> <+name,-name,~name ...> [#token]` / `.tb strategy <bot> reset [#token]` | Change bot strategies or reset one bot to the defaults. A role target requires an in-game caller in a group. |
| `.tb state <bot\|party [leader]> [#token]` | Dump the bot's state record, including the engine's values and its hybrid state keys. The record carries `cons` (the raid consumables the bot holds, `<category>:<aura id>`), `consmiss` (the categories still due, while `TortoiseBots.RaidConsumables` is not `0`) and `consnotcovered` (the slots the table has no item for on that bot's role: an elixir leg it cannot fill, a food buff, a weapon stone or oil). |
| `.tb why <bot> [seconds]` | Record one bot's AI decisions for 30 seconds by default. The duration is limited to 1–120 seconds. |
| `.tb ignore <bot\|party [leader]> <add <guid>\|remove <guid>\|list\|clear> [#token]` | Manage the commander's list of mobs to avoid by unit GUID. |
| `.tb revive <bot\|party [leader]> [#token]` | Revive dead bots in place with full health and mark the revival as practice. |
| `.tb enter <bot\|party [leader]> [trigger <id>\|map <id>] [direct] [#token]` | Send bots into an instance through its client area trigger or, with `TortoiseBots.Run.EnterServerAreaTriggers = 1`, through its server area trigger (the trigger's own conditions and flags are checked per bot on its map and phase, the bot walks into the spawn's real shape and the core's trigger moves it; the leader goes first, and a party member waits outside the shape and is released only into the instance the core would select for it when that is its leader's). With neither selector, use the trigger the leader or first bot is standing in. With `direct`, teleport to the client trigger's destination or instance entrance without walking to the trigger. |
| `.tb enter <character> <map id>` | Report whether the core allows the character to enter the map. |
| `.tb enter <bot\|party [leader]> map 2959 object 656283 [key 277507] [#token]` | Gather at the Sewer Grate before starting the run. Each bot clicks the same object after the previous bot lands in the expected copy. The leader goes first unless carrying the only shared key. Pass the key item to keep one carrier outside until last. No direct transfer. |
| `.tb tele <bot\|party [leader]> <map> <x> <y> <z> [orientation] [revive] [#token]` / `.tb tele <character> to <character> [revive] [#token]` | Teleport to coordinates or beside an online character. Orientation defaults to 0 for coordinates. Add `revive` to allow dead targets. |
| `.tb travel <bot\|party [leader]> <<map> <x> <y> <z>\|stop> [#token]` | Walk/ride a bot or party to a real world coordinate using the travel system (including lifts, transports and cross-map routes) until within 5 yd off any transport, or stop an active `.tb travel` trip; open-world destinations only (an instance map is refused `instance`); logs `TbTravel` events (`started`, `arrived`, `given-up`) in `bot_events.csv`. |
| `.tb instance <leader> <info [map <id>]\|reset\|leave> [#token]` | Show instance and bind information, reset the party's instances, or send its bots out through the instance exit. |
| `.tb role [<character\|party [leader]>] <tank\|healer\|heal\|dps\|none\|clear> [#token]` | Set or clear a role for your own character. The owner, hirer, guild controller or a GameMaster can set a bot’s role within its normal scope. For an unowned bot, its party leader, master or commander can also set the role. |
| `.tb spec <bot\|party [leader]> <0\|1\|2\|spec name\|none> [#token]` | Choose the bot's specialization or return to automatic selection with `none`. |
| `.tb talents <bot>` | Spend available talent points, refit recorded gear and report the resulting talent build. |
| `.tb pet <bot> <give\|call\|dismiss\|show\|order <words>> [#token]` | Give a hunter bot a starter pet, call or dismiss its pet, show pet state or issue a pet order. Scoped player access applies to `order`. |
| `.tb quest <bot> <status\|accept <id or *>\|turnin [id]\|share <id>\|drop <id or all>\|reward <auto\|list\|ask\|reset\|?>> [#token]` | Inspect the quest log, accept quests, talk to a quest giver to turn in eligible quests, share or drop quests, or show or set reward selection. The optional turn-in ID checks whether that quest was rewarded. |
| `.tb ai <bot> <save [preset]\|load [preset]\|list\|reset> [#token]` | Save or load the bot's AI settings, list presets or reset its AI. Omit the name for the default preset. Names are limited to 32 bytes. |
| `.tb cs <bot> [<name> <?\|<index> [action line]>] [#token]` | List the bot's custom strategies, show a named strategy's lines with `?`, or edit a line by index (0 to 4294967295). Omit the action to delete that line. Names are limited to 255 bytes. |
| `.tb blessing <bot\|party\|raid> <status\|<class> <blessing>\|player <name> <blessing>>` | Show or set the requested paladin blessing by class or player. Use `might`, `wisdom`, `kings`, `salvation`, `sanctuary`, `light` or `auto`. GameMaster in game only. |

## Dungeon fill and battlegrounds

| Command | What it does |
| :--- | :--- |
| `.tb lfg join <dungeon id> <tank\|healer\|dps> [#token]` | Put your character in the dungeon-fill queue as group leader. In game only. The role aliases are `heal` and `damage`. |
| `.tb lfg status [<player>] [#token]` | Show who is queued, the dungeon, the role, what is still needed and which bots filled it. |
| `.tb lfg leave [#token]` | Leave the fill queue and release its bots. In game only. |
| `.tb bg status [#token]` | Show the battleground bots: queues, brackets, instances, holds, and each WSG/AB bot's role, objective, step why and node. |
| `.tb bg events [since=<seq>] [#token]` | Show battleground events after the given sequence number. The default is 0. |

The player-side form is `.bot lfg join|status|leave`; it follows the same rules. Battleground fill ships on (`TortoiseBots.Bg.Enable = 1`); set it to `0` to turn the round off. Only WSG and AB are wired by default; add `av` to `TortoiseBots.Bg.Maps` for Alterac Valley, and `random` for the core's random battleground queue (which also needs every map of the core's list to be listed).

## Guild orders

| Command | What it does |
| :--- | :--- |
| `.tb guildorder create <bot> <item id> <amount> [farm\|craft\|buy]` | Give a bot in a guild an order. The default is `farm`. An in-game caller must be able to give orders in that guild. |
| `.tb guildorder create <bot> enchant <spell link or id> [1-24\|inf] [gold=<copper>] [bring=<item>,<item>...] [#token]` | Order an enchant for your own item in game. Gathering time defaults to unlimited (`inf`). If supplied, the gold cap is 0 to 4294967295 copper. The bot enchants the item after a Meet. |
| `.tb guildorder list [<bot\|guild id>] [#token]` / `.tb guildorder <status <bot>\|work <bot> [id]\|cancel <bot>> [#token]` | Read and drive orders. |
| `.tb guildorder search <bot> <farm\|craft\|buy\|enchant> [cat=<kind>] <text>` | Search the order catalogue; `herb`/`herbs` select every Herbalism node item and `ore`/`ores`/`mining` every Mining node item, not just matching names. |
| `.tb guildorder who [<bot\|guild id>] <craft\|farm\|enchant> <text>` | Find a bot that can make or gather the item. |
| `.tb guildorder preview <bot> <farm\|craft\|buy> <item> <amount>`, `.tb guildorder steps <bot>` | Preview an order and its steps. |
| `.tb guildorder access [<bot\|guild id>] [#token]`, `.tb guildorder rank <rank> [#token]`, `.tb guildorder reassign <bot> <new bot> [#token]` | Bank access, setting the bots' shared guild rank in game, and moving an order. |
| `.tb guildorder meet <bot>` | Bring the parties of an enchant order together. Requires the giver in game. |
| `.tb craftorder create <bot> <item id> <amount>` / `status <bot>` / `cancel <bot>` | A crafting order with its own status. |

The order store needs the character-database table `tortoise_bots_guild_order`; if it is missing the command answers `store-unavailable` and the module disables persistence instead of failing the server. See [Install](install.md#database).

## Runs, plans and traces

| Command | What it does |
| :--- | :--- |
| `.tb plan list [#token]` | List the dungeon plans loaded from the world database. |
| `.tb plan <plan> info [#token]` | Show one plan's map, legs and steps. |
| `.tb plan <plan> check <character> [#token]` | Check every unit of the plan against a fresh instance. |
| `.tb plan reload [#token]` | Re-read the plan tables, also while a run is going: a run keeps its plan rows but reads the new unit rows, so change a running plan with `.tb run replan`. After `reload all` the plans are read again only when no run holds one. |
| `.tb run start <leader> <plan> [from step <N>\|from leg <leg>] [until boss\|step <N>\|leg <leg>] [lead=bot\|player] [#token]` | Start a bot-led run or choose player-led mode with `lead=player` (allowed by default). The start sets the named bot tank and any other automatic tank in the party dps; both come back when the run ends. The party must be bound. `from` and `until` apply to bot-led runs only. |
| `.tb run status <leader\|all> [#token]` / `.tb run <pause\|resume\|skip> <leader> [#token]` / `.tb run stop <leader> [reason] [#token]` | Read status, pause, resume, skip a step or stop a run. |
| `.tb run replan <leader> [from step <N>\|from leg <leg>] [until boss\|step <N>\|leg <leg>] [#token]` | Update an existing run to the loaded plan, with an optional restart and stopping point. |
| `.tb run events <leader> [since=<seq>] [#token]` / `.tb run decisions <leader or run id> [since=<seq>] [limit=<n>] [#token]` | Read run events or captured decisions. The default starting sequence is 0. Decision pages default to 50 rows and are limited to 1–200. |
| `.tb run list [<leader>] [#token]` / `.tb run mode <leader> [#token]` / `.tb run here [<leader>] [#token]` | List plans and optionally a run's legs, show the run's current mode, or find the nearest dungeon plan on the character's map. |
| `.tb trace start <run_id> [party [<leader>]\|bot <Name>] [driver=<model>:<effort>:<run>]` / `stop [<run_id>]` / `status` | Record a run trace. The default scope is your party. From the console, name the party leader or a bot. Off until `AiPlayerbot.RunTrace.Enabled = 1`. |

Decision capture is not a command: it starts with a run when `AiPlayerbot.DecisionCapture.Enabled = 1`. See [Decision capture](decision-capture.md).

## Diagnostics

Arena and spell check report `unknown-bot` for an unknown name, `not-in-world` for a character outside the world, `not-a-bot` for a player, and `no-engine` with the bot's `.tb engine <bot> on` command when its engine is off.

Administrators and the server console can run `.tb arena group <bot>[,<bot>...] dummy [seconds]` with 2 to 10 distinct,
online, ungrouped free bots from pool or configured test accounts. Only one group bench can run at a time. The bots
form a temporary party or raid at one passive boss dummy. They use their current roles and return to where they stood.
The default is 60 seconds and the range is 10 to 600. The server log has `[BENCH] group start` and `[BENCH] group end`
around the usual `[BENCH] result` and per-spell lines for each bot. If a bot cannot join, the refusal names it and
gives the reason. The fight starts only after everyone arrives.
If a bot ends the test more than 60 yards from the dummy, the log names it and says it was left in place. The test
clears a remaining attack order on the dummy unless a player or dungeon run has taken over the bot.
A bot taken over during setup or the fight stays where it is when the test ends.

| Command | What it does |
| :--- | :--- |
| `.tb status` | Module enabled state and the number of bot sessions. |
| `.tb version` | The module's version and commit and the core commit, the line a fault report needs (see [Checking the build](install.md#checking-the-build)). |
| `.tb addonhint status <character>` / `.tb addonhint reset <character>` | Whether the character was already told where to get the add-on (`told`, `not-told pending` while the login waits out the delay, or `not-told -`), or clear that flag so the line can be shown again. Refuses while `TortoiseBots.Player.AddonHint = 0`. |
| `.tb unported` | Every `not ported yet` feature and how many times the engine reached it. |
| `.tb perf` | Reset and print the module's per-tick timings, the pathing calls per pass and the slowest pass. |
| `.tb where <bot>` | Report the bot's location, movement, combat and engine status. |
| `.tb threat <bot\|party [leader]> [#token]` | Show each enemy that has the addressed bots on its threat list, its current target and its top three threat entries. |
| `.tb school <bot\|party [leader]> [#token]` | Show the bot's usual and chosen spell schools, plus its target's immunities and damage taken by school. |
| `.tb spells <bot>`, `.tb spell <id>`, `.tb spellscan` | Show a bot's spell book, look up a spell or scan the server's spell data. |
| `.tb item <item id>`, `.tb itemscan <bot> <item id> [<item id> ...] [#token]` | Look up item data or check up to 40 item IDs for a bot, including whether it can equip them. |
| `.tb gear <bot\|party [leader]> <show\|upgrade\|set [spec] [level] [quality]> [#token]`, `.tb gear audit [level\|online] [#token]` | Show equipped gear, run an upgrade pass, apply a generated set or audit gear data and online pool bots. Explicit levels run from 1 to 60. |
| `.tb gearup <character> [level] [role] [replace] [#token]`, `.tb gearup party [#token]` | Fill the character's equipment slots (or every host bot of a party) with the best rare, else uncommon, item it can wear at the level. Level defaults to the character's level. Explicit levels must be 1–60 and cannot exceed the character's level. The role may be `tank`, `healer`, `melee`, `caster`, `ranged` or `dps` (`dps` means the class's own damage role: spell damage for a mage or warlock, melee for a warrior or rogue, ranged for a hunter); without it the stored forced role (a hired bot's role, else the `.tb` role order), then the spec the character plays (an ordered spec, else its talent tree), then its class decide. A slot whose best piece cannot be equipped is filled from the next piece in preference order, and a slot the class's top armour type has no blue or green piece for takes the lower armour type the class can still wear. An item retired by flag or name is never picked. A player's own bot (not your own character, a pool bot or a hire) first gets a bound plain bag of its level in each empty bag slot (`bags=` in the end line); no bag is swapped or destroyed. Only empty or worse slots change, `replace` or not (a worse fallback never displaces a better worn piece); with `replace` (only on a bot whose account is a pool or configured test account; any other account keeps the piece, `why=account-not-allowed`) the piece the swap displaces is destroyed on a test or run bot (a real player's bot keeps it). A dead character is refused before anything changes (`code=dead`: revive it first). An Assassination or Subtlety rogue gets daggers, also when the `.tb spec` is still waiting or is given right after; a worn weapon the spec cannot strike with (or a protection tank's two-hander) is swapped out whatever it scores. |
| `.tb los <a> <b> [map=<id>] [#token]` | The server's own line of sight between two units, a unit and a position, or two positions, with the distance. Two positions require `map=` (1–65535). See [Line of Sight Query](../play/commands/los-query.md). |
| `.tb probe <character> <x,y,z> [<x,y,z>] [#token]` | Check floor height and liquid at a point on the character's map. With a second point, also report the path, its length and where it ends. Up to five calls per second per caller. |
| `.tb trigger <area trigger id> [#token]` | Show the area trigger's map, position, shape and any recorded teleport destination. |
| `.tb snapshot <bot\|party [leader]> [limit=<1-10>] [page=<1-1000>] [#token]` | What a bot has, as data: class, spec, level, spent talents, and worn items with level, stats, enchant and source. Defaults to 5 bots per page and page 1. See [Bot Snapshot](../play/commands/bot-snapshot.md). |
| `.tb camp add [name]`, `.tb camp show [range\|all]`, `.tb camp remove <id>`, `.tb camp check`, `.tb camp now <bot> [spotId\|join]`, `.tb camp status [bot]`, `.tb camp party <player>` | The bots' camp spots: save one where you stand in game (checked as a bot checks it: floor, outdoors, dry, level ground, not a capital, 50 yd from the next), list within 60 yd by default (at the console use `show all`), delete, check every spot's ground now (loads its grid; bad ones are set aside until restart). `now` starts a camp at once without the chance roll or the bot's cooldown (a spot id teleports the bot there; `join` sits it at the nearest fire within 30 yd); `status` shows one bot's camp (with the features at its fire, the next feature it would place and its cooldown), or the fire kinds, the number of camp features bots can place and the active bot camps; `party` runs a player's `campfire` order for their group's bots (tests). |
| `.tb raidchat status` | The party/raid mechanic calls: the master switch, each trigger switch, the bomb spell ids this core knows, the sent and dropped counters per event and per reason, and the groups being tracked. See [Party settings](settings/party.md#raid-and-party-chat-calls). |
| `.tb lootlog [cursor]` | Send a page of loot history for accessible live bots to the add-on. Omit the cursor to start at the newest entries. GameMaster in game only. |

Administrators can use `.tb gearup` on player-owned bots they control. A Fury warrior who can dual wield gets one-handed
weapons in both hands when suitable items are available. In each quality tier, Fury favors a slower main-hand weapon
among weapons within five percent of the best score. When comparing weapons of different qualities for a worn slot,
the role score decides, with higher item level breaking a tie.
An Arms warrior who already has a two-hander keeps that weapon setup, and a tank takes a shield.

## For testing the module

A normal server does not need these commands. They require the GameMaster permission and allow the console unless the row specifies otherwise.

| Command | What it does | Character changes |
| :--- | :--- | :--- |
| `.tb go <bot> <dx> <dy>` | Move the bot to an offset from its current position, in yards along the map axes. | Yes. Position. |
| `.tb hop <bot> <dx> <dy>` | Teleport the bot by the given map offsets, in yards. | Yes. Position. |
| `.tb raid <leader>` | Convert the named leader's party to a raid. | Yes. Group. |
| `.tb attack <bot>` | Chase and attack the nearest living creature the bot can attack within 40 yards. | Yes. Combat. |
| `.tb lootnear <bot>` | Try to take all loot available to the bot from dead creatures within 10 yards. Report corpses with loot and items taken. | Yes. Inventory and corpse loot. |
| `.tb cast <bot> <spell id>` | Cast a spell at your selected unit or yourself. At the console, use the bot's victim or the bot itself. | Possible. Spell effects. |
| `.tb castfail <bot> <spell id> <reason> [interrupt]` | Send the bot a cast failure with a numeric reason. Add `interrupt` to report an interruption of the bot's own cast. | Simulates a cast result. |
| `.tb castlog <bot> [on\|off]` | Show a copy of queued cast results or turn result collection on or off. | Only cast logging. |
| `.tb pushback <bot> <ms>` | Send a cast delay to the bot. Zero or more than 1000 ms adds no wait. | Only the engine's cast wait. |
| `.tb rage <bot> <points>` | Set rage in points. Values above 100 are treated as 100. | Yes. Rage. |
| `.tb hurt [<character>] <0-100>` | Set health to a percentage of maximum, with at least one health. Omit the name to use your own character. | Yes. Health. |
| `.tb power [<character>] <mana\|rage\|energy> <percent>` | Set a power to a percentage of maximum. Values above 100 are treated as 100. Omit the name to use your own character. | Yes. Power. |
| `.tb level <bot> <1-60>` | Set the bot's level, initialize talents for that level and reset experience to zero. | Yes. Level, talents and experience. |
| `.tb train <bot>` | Teach eligible class spells for the bot's level for free. | Yes. Spell book. |
| `.tb mount <bot> [status\|train\|buy]` | Show riding and mount needs by default. Train riding or buy a mount from a nearby NPC with the bot's money. | With `train` or `buy`. |
| `.tb learn [<character>] <spell id> [<spell id> ...] [#token]` | Teach up to 40 spells by ID. Omit the name to use your own character. | Yes. Spell book. |
| `.tb additem <bot> <item id> [count]` | Give an item, with a default and minimum count of one. | Yes. Inventory or equipment. |
| `.tb removeitem [<character>] <item id> [count] [#token]` / `.tb removeitem <character> guid <guid> [#token]` | Destroy items from the bags by ID (all matching bag items if count is omitted or zero), or destroy one bagged or worn instance by GUID. | Yes. Inventory or equipment. |
| `.tb bags <character> [#token]` | List bag stacks, counts and item GUIDs. | None. |
| `.tb equip [<character>] <item id> [replace] [#token]` / `.tb equip [<character>] guid <guid> [#token]` | Equip a new item by ID or equip an existing bag item by GUID. Replacing gear by ID with `replace` can destroy the old item. | Yes. Equipment or inventory. |
| `.tb unequip [<character>] guid <guid> [#token]` | Move a worn item to the bags by its GUID. Omit the name to use your own character. | Yes. Equipment and bags. |
| `.tb use <bot> <item id> [self]` | Use an item from the bot's bags. Add `self` to target the bot. Use item ID 0 to report mana, casting, movement and auras only. | Possible. Item effects and inventory. |
| `.tb run prekill <leader> <plan> before <N> [#token]` | Kill eligible plan enemies before the specified step for a test start. Administrator or server console only. | Changes the instance. |
| `.tb kill <bot\|party [leader]> [#token]` | Kill the addressed bots. | Yes. The bots die. |
| `.tb gm <character> <on\|off> [#token]` | Set the in-game GameMaster mode on a bot you can control or on your own character. | Yes. GameMaster mode. |
| `.tb knock <bot> <speedXY> <speedZ>` | Knock a living bot backward with the specified horizontal and vertical speeds. | Yes. Position and possible fall damage. |
| `.tb speed <bot> <run\|walk\|swim> <rate>` | Set the movement speed multiplier above 0 and up to 10. | Yes. Movement speed. |
| `.tb setskill <bot> <skill id> <value> [max]` | Set a skill's value and maximum. The default maximum is 75 or the given value, whichever is higher. | Yes. Skill. |
| `.tb ranks <class name or id\|lost\|selftest>` | List spell rank chains for a class ID from 1 to 13 or its lowercase name, list chains the loose trainer rule missed with `lost`, or run the rank self-test. | None. |
| `.tb statcensus [#token]` | Count item templates with each nonzero base stat and show its smallest and largest values and a sample item. | None. |
| `.tb grammar selftest [#token]` | Print sample machine-readable replies for checking escaping, continuation lines and error formatting. | None. |
| `.tb link <text> [#token]` | Extract quest, spell and item IDs and item qualifiers from game links in the text. | None. |
| `.tb text <bot> <key> [arg ...]` | Have the bot whisper the chosen module text in your client's language, with the given substitutions. GameMaster in game only. | None. |
| `.tb hear <bot> <sender> <whisper\|party> <text> [#token]` | Feed a message from the named online sender into the bot's chat input and report whether it was queued. | Possible. Accepted chat can lead to bot actions. |
| `.tb guildinvite <inviter> <target>` | The online inviter sends its guild's invite to the target, as `/ginvite` would (a test helper; a pool bot that accepts a real player's invite becomes a guild bot). | May change guild membership if accepted. |
| `.tb arena <bot> <creature entry> [<count>] [level=<n>]`, `.tb arena <bot> dummy [seconds=<n>] [level=<n>] [fightback=0\|1]`, `.tb arena group <bot>[,<bot>...] dummy [seconds]` | Count defaults to 1 and accepts 1 to 5. Creature level defaults to its template and overrides may go up to the core maximum. Dummy time accepts 10 to 600 seconds, dummy level 1 to 255, and the group form takes 2 to 10 bots. The bot fights temporary creatures on GM Island, away from other mobs and players, then goes back where it stood (`[ARENA]` lines in the server log). With `dummy`, runs a timed damage-parity bench against an unkillable dummy with raid-boss armour for its level (default `seconds=60`, `level=63`, passive unless `fightback=1`), logging `[BENCH] result` and per-spell `[BENCH] spell` lines and printing a short summary to GM chat. The `crits` and `misses` fields come from the core's hit roll; damage over time has none, so its ticks count as hits only. `resets=` above 0 on the result line means the dummy left combat mid-fight and lost its debuffs: do not use that fight. | Yes. Movement and combat. |
| `.tb spellcheck <bot> [spell] [casts=<1-60>]`, `.tb spellcheck all [casts=<1-60>]`, `.tb spellcheck <bot> export [spell]` | Defaults to 5 casts. Test tool, level 60 bots only (a lower bot reads `SKIP ... reason=level-60-only`): the bot casts each damage spell of its class at the arena's boss dummy and, for priest, druid, shaman and paladin, its healing spells on itself (the arena sets the bot to half health before each heal); `all` walks one free level 60 bot per class, a class with none reads `SKIP class=<class> reason=no-free-bot`; one `[SPELLCHECK]` line a spell (server log and GM chat). `PASS` needs two things: the server's spell data is the same as in the reference file `forever/data/spell-reference.tsv`, and the hits that land are that data's sum with the bot's spell power, talents and the dummy's armour or resistance. The reference comes from the server's own data, so a value that was already wrong can still pass. The reference file ships with 149 rows from one core across nine classes. Every row records `unknown` because the source build did not report its core version. Spell check still compares those rows. To refresh the snapshot, run `.tb spellcheck <bot> export` once per class bot (it logs one `[SPELLREF]` line per damage or heal effect and does not move the bot), copy those lines without the `[SPELLREF]` prefix into the file, run `python3 forever/tools/gen_data_tables.py`, and rebuild. A difference reads `FAIL data: coefficient 0.857 -> 0.429 (reference core X)`; a spell not in the file reads `SKIP ... reason=no-reference`, and the sum line `done` counts them as `no-reference=<n>`; `all` ends with `[SPELLCHECK] all done ended=finished pass= fail= skip= no-reference=` and, when nothing could be judged because of missing rows, `[SPELLCHECK] FAIL no reference data`, so an empty table is never read as a pass. The bot casts as often as it takes to catch a halved coefficient (at most 60 times), else the line says `not-enough-spell-power-to-judge`. Weapon spells are held to a floor only (half of weapon damage plus the flat part). A spell whose casts all miss is tried once more with double casts; still nothing reads `FAIL ... off=never-landed`. The bot goes back afterwards; its cooldowns are reset and its power filled, reagents and ammunition are used. The bot's AI is held while it casts and given back when the check ends, including on death, logout or server stop, and auras the checked spells left are removed. `all` takes only pool bots nobody owns (never a player's alt) and never one grouped with a player. A bot in a dungeon run (paused included) or played with by another player is refused; when a player invites or groups the bot during a check, or a run takes it, the check ends at once for it (`[SPELLCHECK] SKIP <class>: taken by a player`) and the bot is given back. Our own pool bot that logs in standing on GM Island with no master and no fight running for it is sent to its homebind once. | Yes during casts. Export is read-only. |
| `.tb onyxia <bot> <observe <boss-guid>\|ground <boss-guid> <tank>\|status\|off> [#token]` | Observe the boss, enable the ground test with a named tank, show the current test mode or turn it off. | Ground mode changes combat behavior. |

Spell check includes the core's extra attack power for Rend, Thunder Clap and Rupture, and the maximum mana bonus for
Arcane Wrath. It uses the applied Rupture duration, reads ranged attack power at each Serpent Sting tick and judges
Curse of Agony ticks by their stage. Heal and Lesser Heal use the healing power adjustment for their ranks. Expected
hits and ticks take the caster's spell modifiers and critical damage from the core, and heals also use the caster's
healing percent; the reference carries the core's Lesser Heal coefficient and Arcane Wrath base. Flamestrike
is judged on its impact. Summon Hawk reads `SKIP ... reason=server-core-fault` and is never cast by this check.

## Configuration reload

`.reload config` re-reads the module's own `worldserver.conf.d/tortoisebots.conf` keys: enable, pool, battleground, dashboard, automation, player commands, commander bindings and their friends. From `aiplayerbot.conf` it re-reads only the dungeon-run keys and a few others (among them `DungeonSelfClear`, the `BotLfg*` keys and `ObservabilityRaids`); each setting's Restart note on the [settings pages](configuration.md#settings-index) says whether the reload is enough, and the server log then has a `config reload: run leader keys read again` line. Every other engine setting needs a restart (or a failed load retried by the reload). `TortoiseBots.Pool.Reset` is read only at world startup; `.reload config` never starts a reset.

See [Configuration](configuration.md) for the files and their install rules.

## Commands from the Turtle build that do not exist here

`.bot pool ...`, `.bot camp ...` (now `.tb camp`), `.bot trace ...` and the bare `.ahbot ...` are not registered on ForeverCore. Use the `.tb` commands above; player commands are `.bot` and are listed by `.bot help`, including `.bot ah ...` for the auction house.
