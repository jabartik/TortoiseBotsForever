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

Most commands on this page are **GameMaster or server-console** commands. Players use `.bot` (see [What bots can do](../play/features.md)) and the player-level `.tb` subset (`order`, `role`, `lfg` self, `party` read-out, `master` for their own bots, `pet order`, `los`); admins use the rest of `.tb`.

The module registers `.tb` commands, including `.tb status` and `.tb version`, which answer even when the module is disabled in the config. Commands that need the bot engine refuse when the module was built with `TORTOISEBOTS_SLICE1=OFF`, naming the missing engine: the command-channel commands answer `error code=engine-not-built`, and a human-facing one says so in its own words (`.tb addonhint` answers `TortoiseBots: addonhint: the engine is not built in (this build has no add-on channel).`).

## Permissions

| Commands | Who may run them |
| :--- | :--- |
| Most `.tb` commands | GameMaster, or the server console. A non-GM player may use the scoped subset: `.tb order`, `.tb role`, `.tb lfg` (self), `.tb party` (read-out), `.tb master` (own bots), `.tb pet <bot> order` and `.tb los`; other words answer one GameMaster-only line. |
| `.tb create`, `.tb pool create` | The account-create permission (the same right `.account create` needs). |
| `.tb pool prune confirm` | The account-delete permission (the same right `.account delete` needs). `.tb pool prune` alone is a dry run and needs only GM. |
| `.tb pool purge confirm` | The account-delete permission (the same right `.account delete` needs). `.tb pool purge` alone is a read-only preview and needs only GM. |
| `.tb pool` | GameMaster or server console. |

Answers are one line per result, prefixed `TortoiseBots:`. A refusal carries a short code, for example `TortoiseBots: run: refused no-bot: ...`.

## The bot pool

The pool owns its own accounts (`TBPOOL0001` ...) and characters. See [Managing the bot pool](bot-pool.md) for the registry and reset.

| Command | What it does |
| :--- | :--- |
| `.tb pool create <n>` | Create up to `n` new pool characters, one at a time at `TortoiseBots.Pool.CreatePerMinute` and never past `TortoiseBots.Pool.MaxCharacters`. Needs `TortoiseBots.Pool.Enable = 1`. |
| `.tb pool prune` | Dry run: show failed pool rows and the accounts/characters they would remove. |
| `.tb pool prune confirm` | Remove them after re-checking the database. Requires the account-delete permission. |
| `.tb pool purge` | Read-only preview of retiring the pool: how many pool characters a purge would delete, how many characters on the pool's accounts it would keep, and every fact that blocks it (a guild-claimed bot, an auction listing, guild gold, a player session, a `.tb pool create` job still running, a database read that did not answer). |
| `.tb pool purge confirm` | Delete every ready pool character, one per world tick, after checking the same facts again. Accounts, hired companions, auction-house sellers, player characters and every character that is not a pool character stay. Records no new pool generation and refills nothing; the pool stays paused across restarts until `.tb pool start`. Requires the account-delete permission. |
| `.tb pool pairs fix [dry]` | List pool bots whose race/class pair Forever does not offer, with counts per pair and the total. `fix` deletes and re-creates the eligible bots with valid pairs, one per world tick, using the reset's safety checks; guild-claimed, hired, mastered/owned, guilded and player-grouped bots are skipped and logged with the reason. `fix dry` changes nothing. Needs the account-delete permission for `fix`. |
| `.tb pool purse fix [dry]` | Clamp every ready pool bot's carried gold to the upper bound of its level's starting-purse curve (`AiPlayerbot.PoolStartingPurseCurve` with `AiPlayerbot.PoolStartingPurseSpreadPercent`). `fix` writes the new balances (online bots at once, offline bots in the characters table) and logs each bot and the total removed; `fix dry` only prints what it would do. Guild-claimed, hired, owned, bound and auction-house system characters are skipped. |
| `.tb pool start` | Start the login scheduler (also restarts one that is draining, and clears the pause a purge left). |
| `.tb pool stop` | Drain every pool bot, at five logouts per second. A bot in a running battleground is held until its match ends or `TortoiseBots.Bg.MaxMinutes`. |
| `.tb pool status` | One status block: scheduler state and target, online bots and factions, pool size, returns due, battleground holds, logins in the last minute, the drain queue, the last pass cost, and the reset line `reset=... phase=... targets=... applied=...`. With the day rhythm on it adds `rhythm=on hour=03 pct=30 goal=12 effective=12 walking=0`: the server-local hour (or the pinned one), the curve's percent, the curve's goal, the effective target the pass plans with, and the bots walking out. |
| `.tb pool population <n\|low\|high>` | Change the online target for this run. `low`/`high` use `TortoiseBots.Pool.PopulationLow` (10) and `PopulationHigh` (50). `.reload config` restores `TargetOnline`. With the day rhythm on this is the day's peak; the effective target follows the curve. |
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
| `.tb create <account> <name> <race id> <class id> [gender]` | Create a level 1 character on a pool account, or on an account named in `TortoiseBots.Create.TestAccounts`. A real player's account is refused. |
| `.tb login <character> [<master>\|free]` | Log a character in as a bot. With no master named it uses the in-game caller; `free` makes it a masterless bot that plays on its own. |
| `.tb logout <character>` | Log a bot out. |
| `.tb free <bot> on\|off` | Let a logged-in masterless bot play on its own, or make it stand still. |
| `.tb group <bot> <leader>` / `.tb ungroup <bot>` | Put a bot in a group, or take it out. |
| `.tb guildinvite <inviter> <target>` | The online inviter sends its guild's invite to the target, as `/ginvite` would (a test helper; a pool bot that accepts a real player's invite becomes a guild bot). |
| `.tb master <bot\|party [leader]> <commander\|none>` | Bind a bot or a party to a commander. A run needs the party bound first. |
| `.tb engine <bot> on\|off` | Turn the bot engine on for one bot or switch it to basic follow and assist. |
| `.tb where <bot>` | Show the bot's location and brain. `brain: basic (follow and assist only)` also appears in the dashboard when the bot uses basic behaviour, with a reason in parentheses when available. |

## Party and fight commands

| Command | What it does |
| :--- | :--- |
| `.tb order <bot\|party [leader]> <verb> [arg]` | Queue one party order: `follow`, `stay`, `come`, `attack`, `pull`, `pullback`, `endpull`, `hold`, `free`, `assist`, `co`, `nc`, `release`, `sell`, `buy`, `repair`, `train`, `mail`, `gather`, `craft`, `fly`, `ride`, `ah`, `rest`, `focus`, `role`, and the run-leader verbs. |
| `.tb party <leader> <members...>` | Form a party from named bots. A bot-only party formed here stays together without `.tb master` (skipped by the orphaned-party sweep until disbanded or a real player joins or leaves); a free bot leader keeps leading it. |
| `.tb cmd <verb> ...` | The bound commander's order surface: tactical orders, tasks (`loot`, `open`, `use`, `gossip`, `state`, `lootmethod`), and `place`/`rally`/`fall back`. It answers `not-bound` until a `.tb master` binding stands. |
| `.tb commander status [<commander>]` | Show the bound commander cards, their bots and their state. |
| `.tb cc <bot> <mark> <unit guid\|target> [family]` | Give one bot a crowd-control mark. `.tb cc <bot> clear` removes it. |
| `.tb strategy <bot\|role:...> co\|nc <+name,-name,~name>` | Change a bot's strategies for testing. `<bot> reset` returns to the defaults. |
| `.tb state <bot>` | Dump the bot's state record, including the engine's values and its hybrid state keys. The record carries `cons` (the raid consumables the bot holds, `<category>:<aura id>`), `consmiss` (the categories still due, while `TortoiseBots.RaidConsumables` is not `0`) and `consnotcovered` (the slots the table has no item for on that bot's role: an elixir leg it cannot fill, a food buff, a weapon stone or oil). |
| `.tb why <bot>` | Dump one bot's AI decisions (the why trace). |
| `.tb ignore <bot\|party> [add\|remove\|list] ...` | Keep the commander's bots off named mobs or entries. |
| `.tb revive <bot>` | Revive a dead bot. |
| `.tb tele <bot> ...`, `.tb enter <bot\|party> ...` | Teleport a bot, or send it into an instance through its client area trigger or, with `TortoiseBots.Run.EnterServerAreaTriggers = 1`, through its server area trigger (the trigger's own conditions and flags are checked per bot on its map and phase, the bot walks into the spawn's real shape and the core's trigger moves it; the leader goes first, and a party member waits outside the shape and is released only into the instance the core would select for it when that is its leader's). |
| `.tb enter <bot\|party [leader]> map 2959 object 656283 [key <item>]` | Gather at the Sewer Grate before starting the run. Each bot clicks the same object after the previous bot lands in the expected copy. The leader goes first unless carrying the only shared key. Pass the key item to keep one carrier outside until last. No direct transfer. |
| `.tb travel <bot\|party [leader]> <map> <x> <y> <z> \| stop` | Walk/ride a bot or party to a real world coordinate using the travel system (including lifts, transports and cross-map routes) until within 5 yd off any transport, or stop an active `.tb travel` trip; open-world destinations only (an instance map is refused `instance`); logs `TbTravel` events (`started`, `arrived`, `given-up`) in `bot_events.csv`. |

## Dungeon fill and battlegrounds

| Command | What it does |
| :--- | :--- |
| `.tb lfg join <dungeon id> <tank\|healer\|dps>` | Put the sender's own character in the module's dungeon-fill queue as a group leader. |
| `.tb lfg status [<player>]` | Show who is queued, the dungeon, the role, what is still needed and which bots filled it. |
| `.tb lfg leave` | Leave the fill queue and release its bots. |
| `.tb bg status` | Show the battleground bots: queues, brackets, instances, holds, and each WSG/AB bot's role, objective, step why and node. |
| `.tb bg events [since=<seq>]` | Show the battleground event ring. |

The player-side form is `.bot lfg join|status|leave`; it follows the same rules. Battleground fill ships on (`TortoiseBots.Bg.Enable = 1`); set it to `0` to turn the round off. Only WSG and AB are wired by default; add `av` to `TortoiseBots.Bg.Maps` for Alterac Valley, and `random` for the core's random battleground queue (which also needs every map of the core's list to be listed).

## Guild orders

| Command | What it does |
| :--- | :--- |
| `.tb guildorder create <bot> <item id> <amount> [farm\|craft\|buy]` | Give a bot in a guild an order. The sender must be able to give orders in that guild. |
| `.tb guildorder create <bot> enchant <spell link or id> [hours\|inf] [gold=<copper>] [bring=<item>,<item>]` | Order an enchant the bot knows: the giver's item is enchanted after a Meet. |
| `.tb guildorder list\|status <bot>\|work <bot> [id]\|cancel <bot>` | Read and drive orders. |
| `.tb guildorder search <bot> <farm\|craft\|buy\|enchant> [cat=<kind>] <text>` | Search the order catalogue; `herb`/`herbs` select every Herbalism node item and `ore`/`ores`/`mining` every Mining node item, not just matching names. |
| `.tb guildorder who [<bot\|guild id>] <craft\|farm\|enchant> <text>` | Find a bot that can make or gather the item. |
| `.tb guildorder preview <bot> <farm\|craft\|buy> <item> <amount>`, `.tb guildorder steps <bot>` | Preview an order and its steps. |
| `.tb guildorder access`, `.tb guildorder rank <rank>`, `.tb guildorder reassign <bot> <newBot>` | Bank access, the bots' shared guild rank, and moving an order. |
| `.tb guildorder meet <bot>` | Bring the parties of an enchant order together. |
| `.tb craftorder create <bot> <item id> <amount>` / `status <bot>` / `cancel <bot>` | A crafting order with its own status. |

The order store needs the character-database table `tortoise_bots_guild_order`; if it is missing the command answers `store-unavailable` and the module disables persistence instead of failing the server. See [Install](install.md#database).

## Runs, plans and traces

| Command | What it does |
| :--- | :--- |
| `.tb plan list` | List the dungeon plans loaded from the world database. |
| `.tb plan <plan> info` | Show one plan's map, legs and steps. |
| `.tb plan <plan> check <character>` | Check every unit of the plan against a fresh instance. |
| `.tb plan reload` | Re-read the plan tables, also while a run is going: a run keeps its plan rows but reads the new unit rows, so change a running plan with `.tb run replan`. After `reload all` the plans are read again only when no run holds one. |
| `.tb run start <leader> <plan> [from step <N>\|from leg <leg>] [until boss\|step <N>\|leg <leg>] [lead=player]` | Start a bot-led run or choose player-led mode with `lead=player` (allowed by default). The start sets the named bot tank and any other automatic tank in the party dps; both come back when the run ends. The party must be bound. |
| `.tb run status <leader\|all>` / `.tb run pause\|resume\|stop <leader>` / `.tb run events <leader> [since=<seq>]` | Follow and control the run. |
| `.tb trace start <run_id> [party [<leader>]\|bot <Name>] [driver=<...>]` / `stop [<run_id>]` / `status` | Record a run trace. Off until `AiPlayerbot.RunTrace.Enabled = 1`. |
| `.tb why <bot>` | One bot's decision trace (why trace). |

Decision capture is not a command: it starts with a run when `AiPlayerbot.DecisionCapture.Enabled = 1`. See [Decision capture](decision-capture.md).

## Diagnostics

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
| `.tb spells <bot>`, `.tb spell <id>`, `.tb spellscan`, `.tb castlog <bot>`, `.tb castfail <bot>` | Spell book, spell data, cast log and cast failures. |
| `.tb item <item id>`, `.tb itemscan`, `.tb gear <bot>`, `.tb equip <bot> <item id> [replace]`, `.tb equip <bot> guid <guid>`, `.tb additem <bot> <item id>`, `.tb removeitem <bot> <item id>`, `.tb removeitem <bot> guid <guid>`, `.tb bags <bot>`, `.tb unequip <bot> guid <guid>` | Item templates, bot gear and bags. |
| `.tb gearup <character> [level] [role] [replace]`, `.tb gearup party` | Fill the character's equipment slots (or every host bot of a party) with the best rare, else uncommon, item it can wear at the level. The role may be `tank`, `healer`, `melee`, `caster`, `ranged` or `dps` (`dps` means the class's own damage role: spell damage for a mage or warlock, melee for a warrior or rogue, ranged for a hunter); without it the stored forced role (a hired bot's role, else the `.tb` role order), then the spec the character plays (an ordered spec, else its talent tree), then its class decide. A slot whose best piece cannot be equipped is filled from the next piece in preference order, and a slot the class's top armour type has no blue or green piece for takes the lower armour type the class can still wear. Only empty or worse slots change, `replace` or not (a worse fallback never displaces a better worn piece); with `replace` (only on a bot whose account is a pool or configured test account; any other account keeps the piece, `why=account-not-allowed`) the piece the swap displaces is destroyed on a test or run bot (a real player's bot keeps it). A dead character is refused before anything changes (`code=dead`: revive it first). An Assassination or Subtlety rogue gets daggers, also when the `.tb spec` is still waiting or is given right after; a worn weapon the spec cannot strike with (or a protection tank's two-hander) is swapped out whatever it scores. |
| `.tb level <bot> <level>`, `.tb train <bot>`, `.tb mount <bot>`, `.tb hurt <bot> <damage>`, `.tb power <bot> <type> <amount>` | Test-kit state changes. |
| `.tb arena <bot> <creature entry> [count 1-5] [level=<n>]`, `.tb arena <bot> dummy [seconds=60] [level=63] [fightback=0\|1]` | Test arena: the bot fights temporary creatures on GM Island, away from other mobs and players, then goes back where it stood (`[ARENA]` lines in the server log). With `dummy`, runs a timed damage-parity bench against an unkillable dummy with raid-boss armour for its level (default `seconds=60`, `level=63`, passive unless `fightback=1`), logging `[BENCH] result` and per-spell `[BENCH] spell` lines and printing a short summary to GM chat. The `crits` and `misses` fields come from the core's hit roll; damage over time has none, so its ticks count as hits only. `resets=` above 0 on the result line means the dummy left combat mid-fight and lost its debuffs: do not use that fight. |
| `.tb spellcheck <bot> [spell] [casts=5]`, `.tb spellcheck all [casts=5]`, `.tb spellcheck <bot> export [spell]` | Test tool, level 60 bots only (a lower bot reads `SKIP ... reason=level-60-only`): the bot casts each damage spell of its class at the arena's boss dummy and, for priest, druid, shaman and paladin, its healing spells on itself (the arena sets the bot to half health before each heal); `all` walks one free level 60 bot per class, a class with none reads `SKIP class=<class> reason=no-free-bot`; one `[SPELLCHECK]` line a spell (server log and GM chat). `PASS` needs two things: the server's spell data is the same as in the reference file `forever/data/spell-reference.tsv`, and the hits that land are that data's sum with the bot's spell power, talents and the dummy's armour or resistance. The reference comes from the server's own data, so a value that was already wrong can still pass. The reference file ships with 149 rows from one core across nine classes. Every row records `unknown` because the source build did not report its core version. Spell check still compares those rows. To refresh the snapshot, run `.tb spellcheck <bot> export` once per class bot (it logs one `[SPELLREF]` line per damage or heal effect and does not move the bot), copy those lines without the `[SPELLREF]` prefix into the file, run `python3 forever/tools/gen_data_tables.py`, and rebuild. A difference reads `FAIL data: coefficient 0.857 -> 0.429 (reference core X)`; a spell not in the file reads `SKIP ... reason=no-reference`, and the sum line `done` counts them as `no-reference=<n>`; `all` ends with `[SPELLCHECK] all done ended=finished pass= fail= skip= no-reference=` and, when nothing could be judged because of missing rows, `[SPELLCHECK] FAIL no reference data`, so an empty table is never read as a pass. The bot casts as often as it takes to catch a halved coefficient (at most 60 times), else the line says `not-enough-spell-power-to-judge`. Weapon spells are held to a floor only (half of weapon damage plus the flat part). A spell whose casts all miss is tried once more with double casts; still nothing reads `FAIL ... off=never-landed`. The bot goes back afterwards; its cooldowns are reset and its power filled, reagents and ammunition are used. The bot's AI is held while it casts and given back when the check ends, including on death, logout or server stop, and auras the checked spells left are removed. `all` takes only pool bots nobody owns (never a player's alt) and never one grouped with a player. A bot in a dungeon run (paused included) or played with by another player is refused; when a player invites or groups the bot during a check, or a run takes it, the check ends at once for it (`[SPELLCHECK] SKIP <class>: taken by a player`) and the bot is given back. Our own pool bot that logs in standing on GM Island with no master and no fight running for it is sent to its homebind once. |
| `.tb onyxia <bot> observe <boss-guid>\|ground <boss-guid> <tank>\|status\|off` | The Onyxia ground/observer test kit. |
| `.tb los <a> <b> [map=<id>]` | The server's own line of sight between two units, a unit and a position, or two positions, with the distance. Read-only; see [Line of Sight Query](../play/commands/los-query.md). |
| `.tb snapshot <bot\|party [leader]> [limit=<1-10>] [page=<n>]` | What a bot has, as data: class, spec, level, spent talents, and worn items with level, stats, enchant and source. Read-only; see [Bot Snapshot](../play/commands/bot-snapshot.md). |
| `.tb camp add [name]`, `.tb camp show [range\|all]`, `.tb camp remove <id>`, `.tb camp check`, `.tb camp now <bot> [spotId\|join]`, `.tb camp status [bot]`, `.tb camp party <player>` | The bots' camp spots: save one where you stand (checked as a bot checks it: floor, outdoors, dry, level ground, not a capital, 50 yd from the next), list, delete, check every spot's ground now (loads its grid; bad ones are set aside until restart). `now` starts a camp at once without the chance roll or the bot's cooldown (a spot id teleports the bot there; `join` sits it at the nearest fire within 30 yd); `status` shows one bot's camp (with the features at its fire, the next feature it would place and its cooldown), or the fire kinds, the number of camp features bots can place and the active bot camps; `party` runs a player's `campfire` order for their group's bots (tests). |
| `.tb raidchat status` | The party/raid mechanic calls: the master switch, each trigger switch, the bomb spell ids this core knows, the sent and dropped counters per event and per reason, and the groups being tracked. See [Party settings](settings/party.md#raid-and-party-chat-calls). |

Administrators can use `.tb gearup` on player-owned bots they control. A Fury warrior who can dual wield gets one-handed
weapons in both hands when suitable items are available. In each quality tier, Fury favors a slower main-hand weapon
among weapons within five percent of the best score. When comparing weapons of different qualities for a worn slot,
the role score decides, with higher item level breaking a tie.
An Arms warrior who already has a two-hander keeps that weapon setup, and a tank takes a shield.

## Configuration reload

`.reload config` re-reads the module's own `worldserver.conf.d/tortoisebots.conf` keys: enable, pool, battleground, dashboard, automation, player commands, commander bindings and their friends. From `aiplayerbot.conf` it re-reads only the dungeon-run keys and a few others (among them `DungeonSelfClear`, the `BotLfg*` keys and `ObservabilityRaids`); each setting's Restart note on the [settings pages](configuration.md#settings-index) says whether the reload is enough, and the server log then has a `config reload: run leader keys read again` line. Every other engine setting needs a restart (or a failed load retried by the reload). `TortoiseBots.Pool.Reset` is read only at world startup; `.reload config` never starts a reset.

See [Configuration](configuration.md) for the files and their install rules.

## Commands from the Turtle build that do not exist here

`.bot pool ...`, `.bot camp ...` (now `.tb camp`), `.bot trace ...` and the bare `.ahbot ...` are not registered on ForeverCore. Use the `.tb` commands above; player commands are `.bot` and are listed by `.bot help`, including `.bot ah ...` for the auction house.
