---
id: play-commands-addon
title: TortoiseBotsForeverManager Addon
category: play
summary: Installing the Forever addon, what its tabs do, and the TBM messages the server answers.
tags: [addon, tbm, gui, player-controls]
relates_to:
  - play-commands
  - play-getting-started
  - play-commands-bot-panel
---

# TortoiseBotsForeverManager Addon

**TortoiseBotsForeverManager** is the addon for the Forever build. It gives the bots' orders and state a graphical face: party orders, the roster, inventory, behaviour toggles, loot history, guild orders and the run status.

## Installation

1. Download the addon from <https://gitlab.com/tortoisebots/TortoiseBotsForeverManager>.
2. Extract it so the file lands at:
   ```text
   World of Warcraft/Interface/AddOns/TortoiseBotsForeverManager/TortoiseBotsForeverManager.toc
   ```
   (not inside a second folder of the same name).
3. Log in and type `/tbfm` in chat to open or close it. `/tb`, `/tbot` and `/tortoise` work too.

Playing without it works too. When the server enables the hint (`TortoiseBots.Player.AddonHint = 1`; it is off by default), a client that has sent no add-on message by about 45 seconds after entering the world gets one system line saying that the bots have a control panel and where to get it. The line is shown once per character and does not come back on a later login; a GameMaster can clear that with `.tb addonhint reset <character>`. GameMasters and higher security levels never get the line themselves. The delay is `TortoiseBots.Player.AddonHintDelay` (45 seconds by default, kept between 10 and 300).

It is a different addon from the Turtle build's TortoiseBotsManager. The two share a protocol dialect, not a UI.

## Tabs

The window groups the work the way a party does it. Fight, Camp, Party, Guild, Roster and Log are always shown; Raid appears while you are in a raid, and Dungeon and Loot appear only when the server advertises `dungeon-run` or `loot-log`.

| Tab | What it is for |
| :--- | :--- |
| **Fight** | The party in a pull: attack, pull, crowd control and the combat toggles. |
| **Camp** | Between pulls: rest, loot, repair, sell, the camp and ready orders. |
| **Party** | Who does what: roles, follow and stay, formation, buffs and blessings. |
| **Roster** | Who is logged in: your owned characters, their state and the login, logout, invite and summon actions. |
| **Armory** | Gear readiness: the spec and role each of your bots plays, hit and tank defense against an opponent three levels up, and a strip of equipped slots marking empty slots and missing permanent enchants. Lists claimed guild bots, your own alts in the guild and your party bots, online or offline; the equipment strip appears only for an online bot. Shown when the server advertises `armory`. |
| **Guild** | The claimed guild bots, their professions and gear lock, and their guild orders. |
| **Raid** | The raid layout and raid-only orders; shown only while you are in a raid. |
| **Dungeon** | The dungeon run status and plans; shown only when the server advertises the `dungeon-run` capability. |
| **Boss plans** | In the left menu under Command, next to Raid and shown also outside a raid: set how the bots play each boss (kill order, area spells, fear, other crowd control, the tank's position); shown only when the server advertises `boss-plans`. See [Boss plans](../boss-tactics.md#boss-plans). |
| **Loot** | Loot and roll history; shown when the server advertises `loot-log`. New loot and roll rows arrive live as the bots find them, without re-requesting a page. |
| **Log** | The protocol log: every `TBM:` line the server sent, for support and checking a panel. |

## What the server answers

The addon normally sends short verbs over the addon channel. The Forever server registers these verbs:

| Verb | What it does |
| :--- | :--- |
| `action <intent>` | The party-wide orders: `attack`, `stop`, `follow`, `stay`, `flee`, `guard`, `stance`, `engage`, `rebuff`, `interrupt`, `pull`, `pullback`, `end pull`, `come`, `hold`, `comestay`, `free`, `focus skull`, `cc <mark> [bot]`, `cc clear [bot]`, `aoe [on\|off\|status]`, `loot [on\|off\|status]`, `auto cc [on\|off\|status]`, `sap [on\|off] [bot]`, `corpse run`, `campfire`, `release`, `repair`, `sell`, `learn`, `rest`, `drink`, `eat`, `use [bot]`, `ready`, `trade`, `raid status`, `raid tankface` and `raid douse`. The `raid custom` intents are refused because that content does not exist on ForeverCore. The **Auto CC** toggle (`auto cc [on\|off\|status]`) is on by default for bots owned by a real player in a party (open world and 5-man dungeons); raids, battlegrounds and a guided dungeon run keep their own crowd-control rules. An explicit off from the addon or `.bot action auto cc off` is saved with the bot's strategies, so it survives a reload and wins over the default. |
| `free` | A bare `free` from an older panel: the same order as `action free`. |
| `formation [botName] <formation>` | The party formation, or that bot's (the formation word may come first). |
| `strategy <+/-/~>name[,name...] [@role\|botName]` / `strategy reset` | The scoped bots' strategies. |
| `downtime` | The same town errand as `.bot downtime`: the panel gets the ok line or the refusal code. |
| `roster` / `list` | The roster snapshot, the handshake trailer and the party's bot states. |
| `who`, `stats`, `add`, `logout`, `remove`, `summon`, `invite`, `uninvite`, `revive`, `dungeon`, `maintenance`, `autogear`, `hire`, `status`, `lease`, `command`, `cc`, `ready`, `loot`, `focus`, `release`, `corpse`, `corpserun`, `learn` | The same words as the `.bot` commands of those names (`hire` is the fast path and needs `AiPlayerbot.HireAnywhere`). `revive` answers the same `TBM:ACTION_ACK\|revive\|<scope>\|<count>\|<detail>` line: `bot:<Name>` with count 1 for one bot, and `party` with the number raised for `revive all` (its `revive-row` lines are sent as data before it). `uninvite` is the `.bot uninvite <bot>` command: it removes a bot you control from your party and keeps it online; the addon's **Kick from group** button uses it. A hired companion would be dismissed by leaving, so `uninvite` refuses it (the refusal it gets is the command's own). |
| `role <bot\|self> <tank\|healer\|dps\|clear\|spec>` | The `.bot role` command: the bot's combat role or a class spec, with the kit and gear following. The Party tab's role and spec pickers send it. |
| `talents <bot> [reset]` | The `.bot talents` command: spend the bot's free talent points, or with `reset` wipe and re-spend its build. |
| `armory [<botName>]` | The gear readiness snapshot of the bots you may order (the `.bot armory` command): claimed guild bots, your own alts in the guild and your party bots, online or offline. Offline bots get a row with their cached name, class and level but no equipment strip. Answers `TBM:ARMORY_BEGIN`, one `TBM:ARMORY` per bot and a `TBM:ARMORY_EQ` strip for each online bot, `TBM:ARMORY_END`, then the `TBM:ACTION_ACK\|armory\|roster\|<count>\|-` line. Advertised as the `armory` capability. |
| `alts` | One line per owned bot playing on its own (free mode). |
| `inv` / `inventory` / `item` | The inventory snapshot, and item moves into and out of a bot's bags. |
| `trade` | Drives a trade window with a bot. |
| `behavior`, `totem`, `blessing`, `choice`, `service` | The class and behaviour orders behind those `.bot` verbs. `behavior`, `totem`, `blessing` and `choice` take `bot`, `party` or `raid`, and `raid` resolves every bot in the raid, not only your subgroup; `service` takes `bot` or `party`. |
| `professions` | A bot's profession skills, known recipes and the recipes it could learn. |
| `lootlog` | Paged loot and roll history. Rows for new loot and roll votes are also pushed live as bots find them. |
| `order` | Guild orders: list, search, preview, steps, the guild-bot rank report, and the give (`farm`, `craft`, `buy`, `enchant`), `cancel`, `reassign` and `meet` mutations. |
| `bossplan <instances\|bosses <map>\|set <map> <boss> <setting> <value>\|reset <map> <boss>\|reset all>` | Your boss plans (the Boss plans view; the chat form is `.bot tactics`). `instances` and `bosses <map>` list the instances, the bosses and each boss's adds with your settings; `set` takes `kill default\|adds\|boss`, `kill custom <entry,entry,...>` (the first entry is killed first; the list may hold the boss), `aoe default\|none`, `fear default\|never`, `cc default\|never` and `tank default\|here` (`here` is where you stand now); `reset` clears one boss, `reset all` every boss in every instance. A change answers a fresh `TBM:BOSSPLAN_STATUS`, the boss's `TBM:BOSSPLAN_ROW_BEGIN` ... `ROW_END` block and one `TBM:ACTION_ACK\|bossplan set\|self\|1\|<map>:<boss>:<setting>`; a refusal is a `TBM:ACTION_ERR\|bossplan set:<map>:<boss>:<setting>\|<code>\|<text>` with the code `disabled`, `usage`, `unknown-instance`, `unknown-boss`, `multi-boss`, `no-adds`, `bad-order`, `tank-placed`, `not-inside`, `no-route`, `hazard` or `no-account`. Needs the `boss-plans` capability. |
| `command <bot> bank [query]` | The bank panel's transport: `command <bot> bank` lists the bot's personal bank at a nearby banker, `command <bot> bank <item>` deposits and `command <bot> bank -<item>` withdraws, exactly as the [whisper words](whispers.md#banking) do. The bank words are claimed by the whisper path; any other `command` tail runs as the `.bot command` proxy. |
| `command <bot> spells` | The spell panel requests up to 150 active spells over the addon channel. Crafting rows begin with a spell link so the panel can read them. |
| `command <bot> cast <spell>` | Sends the same cast order as a whisper. Clear your target for a long party buff. |
| `ai` | Saved strategy presets. Resetting the bot's AI clears only the default preset's saved settings. |
| `features` | The server's player-facing switches; `features all <text>` searches the module's settings. |
| `run` | Run status, the nearest plan (`run here`) and the plan list; `run start [<plan>] ...`, `run pause`, `run resume`, `run stop [reason]` and `run events [since=<seq>]` drive the player commander's run (`.bot run`) and answer its lines plus the one `TBM:ACTION_ACK`/`TBM:ACTION_ERR`. |
| `commander bind party [<LeadBot>]` / `commander bind <LeadBot> [<Bot> ...] [inparty]` / `commander unbind` / `commander status` / `commander view on\|off` | The player's binding of its own bots (`AiPlayerbot.RemoteCommander`/`AiPlayerbot.DungeonSelfClear`): the same handler and the same human lines as `.bot commander`, sent as addon lines plus the one `TBM:ACTION_ACK`/`TBM:ACTION_ERR` with the intent `commander bind`, `commander unbind`, `commander status` or `commander view`. Advertised as `commander`, `commander:bind`, `commander:unbind`, `commander:status`, `commander:view`; with the view on, the server also pushes the `TBM:VIEW` frames described in [Commander Commands](commander.md#perception-feed-bot-commander-view-onoff). |
| `cmd <order> [arguments]` | The player's orders over that binding: the same handler and the same lines as `.bot cmd <order>` (the `.tb cmd` order set), sent as addon lines plus the one `TBM:ACTION_ACK\|cmd <order>\|<scope>\|<n>\|<result>` or `TBM:ACTION_ERR\|cmd <order>\|<code>\|<text>`. Advertised as `cmd`. |

A verb the server cannot run answers one `TBM:ACTION_ERR|<verb>|<code>|<text>` line, so the addon never waits forever. The addon's Free button sends `action free` (older panels sent a bare `free`); both are the free-move order now.

### Update notice

At server start the module asks GitLab once, in the background, for the newest release of the module and of the addon. The answer rides the handshake as `TBM:LATEST|<module>|<addon>`; the addon compares the two tags with what is installed and offers the newer download. The `TBM:CAPS` token `min-addon=1.1.0` names the oldest addon release that never falls back to a GameMaster-only `.tb` chat word for a non-GM player; an older addon must show an update notice instead of using that fallback. An offline server, a failed or rate-limited lookup and `AiPlayerbot.UpdateCheck = 0` all leave both fields as `-`, and the addon shows nothing. Nothing about the lookup blocks startup: it is one `curl` with a short timeout, off the world thread.

### Capabilities

The handshake sends `TBM:CAPS` with the features this server really has. What does not fit one 255-byte message follows in `TBM:CAPS_MORE` lines, which add to the list (addons up to 1.3.0 read only the first line, so the flags of server switches come first). Always: `claimed-roster`, `min-addon=1.1.0`, `inventory`, `professions`, `loot-log`, `behavior`, `service`, `totem`, `blessing`, `blessing-player`, `choice`, `ai`, `pull-seconds`, `flee`, `engage`, `use-object`, `armory`, `guild-orders`, `guild-order-steps`; in the engine build also `dungeon-run` (the `run` verb) and `focus-mark` (the direct `focus` verb). Live-config capabilities are appended only when their switch is enabled: `downtime` (`TortoiseBots.World.Downtime`), `autogear` (`AiPlayerbot.OwnedBotAutogearEnabled`), and `upkeep` (`AiPlayerbot.OwnedBotMaintenanceEnabled`), `dungeon-teleport` (`TortoiseBots.Player.DungeonTeleport`, off by default), `campfire` and `campfire-pick` (`AiPlayerbot.CampEnabled`), and `boss-plans` (`TortoiseBots.Player.BossPlans`, off by default; off hides the Boss plans entry, and the Server features list names the switch). `guild-order-nobuy` is added while `AiPlayerbot.GuildOrderPlayerBuy` is off, so the addon hides its Buy option; with the switch on the token is absent and Buy is offered. `guild-order-farm` is added while `AiPlayerbot.GuildOrderPlayerFarm` allows any Farm order; without it the addon hides Farm. The token carries no source filter: the addon offers every Farm filter, and the server names the unsupported source when a give is refused. The addon's Farm window offers the Herbs, Ore, Cloth, Leather and Fish filters; a server that refuses a source says so when the player gives it. For a GameMaster: `tb-gm`. When companion hiring is on: `hiring`; when `.bot hire` works away from a recruiter: `hire-anywhere`. The addon only lights a button whose capability is on the line.

The Raid Hire page needs `hire-raid`, sent on each handshake when `AiPlayerbot.HireEnabled`,
`AiPlayerbot.HireAnywhere`, and `TortoiseBots.Raid.Enable` are all enabled. The shipped settings hide the page.

### Raid hire

- After the capability lines and before `TRANSPORT`, a handshake with `hire-raid` sends
  `TBM:HIRE_INFO|<maxCompanions>|<free>|<feesEnabled>|<highestUnlockedTier>|<raidsEnabled>|<default20>|<default40>|<spread>`.
  Flags are 0 or 1. The `free` flag follows the player's fee waiver and `feesEnabled` reflects the configured fees.
  Unlocked tiers are 0 to 6. The default compositions come from the `zg` and `mc` presets.
  The spread field is empty if it would exceed the 255-byte limit.
- `hire raid quote <composition> [tier]` returns `TBM:HIRE_RAID_QUOTE|<planned>|<feeCopper>|<free>|<reason>`.
  An empty reason means the plan passed. A quote creates no hires, charges no fee, and leaves the group as it was.
- `hire raid stop` ends the current job with its normal
  `TBM:HIRE_RAID|partial|<hired>|<planned>|<t>|<h>|<d>|<tier>|<fee>|stopped by player` summary.
  With no active job it returns a refusal.
- Each attempted seat sends `TBM:HIRE_RAID_STEP|<n>|<planned>|<class>|<role>|<spec>|<ok or err>|<reason>`.
  Progress and summaries use the addon channel and each command also receives one action ACK or ERR.
- Explicit entries such as `3 warrior:tank:protection:orc:male` carry the requested class, role, spec, race, and gender.
  See the full [raid hire command](roster-and-hiring.md#bot-hire-raid).

## Transport

- The client sends addon messages on the prefix `TBM`. The server accepts them when they arrive as your own self-whisper or on the group addon channel.
- On the roster reply the server names the channel it accepts in `TBM:TRANSPORT|<party|whisper|none>`: `party` while you are in a non-battleground group (or have a pre-battleground group) and the server's addon channel is on; `whisper` when the server's addon channel is on and you are solo or in a battleground group without a pre-battleground group (the addon sends self-whispered `TBM` addon messages and receives self-whispered replies); `none` when the addon channel is off. Older addons that only treat `party` as an addon channel treat `whisper` the same as `none` and fall back to plain `.bot` chat, so this is backward compatible.
- Commands are queued per requester and drained on the world thread; the cap is 128 pending commands per player. Past the cap, the excess is dropped and one error line says how many.
- After the server has received TBM from your character during this server run, the addon can send `.bot inv`, `.bot inventory`, `.bot item`, `.bot professions`, `.bot lootlog`, `.bot bossplan`, `.bot order` and `.bot roster` through chat if it loses its command channel. The chat commands share the addon queue, order and limit, and replies still arrive as TBM addon messages. The player chat checks and the usual addon command permissions both apply.
- Without a TBM message from your character, `.bot roster` lists bots in chat and the other seven commands say they need the game addon, with chat alternatives where available. `.bot who`, `.bot list`, `.bot run ...` and `.bot features` still reply in chat.
- Addon messages hold up to 255 bytes each way. A longer addon reply line is cut at 255 bytes (the server logs that once). Structured lists can use counted `BEGIN`/`END` messages so each row fits.
- The addon's `run list` reply sends `Dungeon plans: ...` as one system chat message if the list exceeds 255 bytes. It fits up to 4,000 bytes by omitting whole entries from the end and logs the omission once. The reply includes a TBM acknowledgement with the number of plans sent, including for shorter lists sent on the addon channel.
- Addon-language chat never commands a bot: a `TBM` message is a request to the addon channel, not an order to a bot's AI.

## Message streams

Every structured line starts with `TBM:`. The ones the Forever server sends:

| Stream | Meaning |
| :--- | :--- |
| `VERSION`, `PROTO`, `LATEST`, `VERBS_BEGIN`, `VERBS`, `VERBS_END`, `CAPS`, `CAPS_MORE`, `TRANSPORT` | Handshake: module version, protocol level and minimum addon level, update-check result (`-` when unknown), capabilities and the command channel. `VERBS_BEGIN` gives the token count, `VERBS` carries comma-separated tokens, and `VERBS_END` ends the list. |
| `ORDER_FAIL` | A queued order failed. Fields are bot, verb, code and the same message sent in chat. The same bot, verb and code are reported at most once every 8 seconds. |
| `ROSTER_BEGIN`, `ROSTER`, `ROSTER_END` | The roster: one row per bot listed by `.bot who` except hired companions (`guid`, name, class id, state, grouped, location, class name). The state is `online`, or `removing` once its session has been asked to log out. A hired companion is not a row (its Logout would delete it); `BOTSTATE` still names it, so the bot panels work. With `AiPlayerbot.CampEnabled` on, a row with camp details ends with the fields `-`, class name, camp summary and remaining cooldown in seconds. |
| `ALTBOTS` | Comma-separated alts of yours playing on their own (`AiPlayerbot.AltBots`). |
| `ALTSUM`, `ALTSUM_END` | One away-summary line per such alt (level, gold, quests, deaths, equipped upgrades, zone), then the count. |
| `CC_ASSIGN_BEGIN`, `CC_ASSIGN`, `CC_ASSIGN_END` | The party bots holding a crowd-control mark. |
| `CLAIMED_BEGIN`, `CLAIMED`, `CLAIMED_END` | The Guild tab: one row per guild bot you control (`guid`, name, class id, level, state, grouped, location, gear lock, professions, alt flag, class name), then your own alts playing on their own in your guild (alt flag 1). The state reads `starting`, `online`, `removing` or `offline`; professions are `<skillId>:<value>` pairs in ascending skill order (`-` when none); the gear lock is 1 for an own alt at level 60 and for a claimed guild bot at level 60 when `AiPlayerbot.ClaimedBotSelfEquip` is off. With `AiPlayerbot.CampEnabled` on, a row with camp details adds the camp summary and remaining cooldown in seconds after the class name. |
| `BOTSTATE_BEGIN`, `BOTSTATE`, `BOTSTATE_END` | Roster rows carry movement for every visible party bot. If the requester can use Behaviour on that bot, the row also carries switches, focus, active specs, and the last Behaviour reading for bag space and eligible gifts. Whole fields fit within 255 bytes. A named Behaviour read updates just that bot. |
| `ARMORY_BEGIN`, `ARMORY`, `ARMORY_EQ`, `ARMORY_END` | The gear readiness snapshot from `.bot armory`/the `armory` verb: the claimed guild bots, your own alts in the guild and your party bots, online or offline. A row carries spec, role, hit and defense against an opponent three levels up, and stats; an offline row has the cached name, class and level and `-` stats. One `slot:itemId:enchantId:miss:quality` strip follows each online bot only (a strip longer than one message arrives in numbered `part/parts` lines). The shapes are on the [Bot Panel](bot-panel.md#bot-armory) page. |
| `INV_BEGIN`, `INV_EQ`, `INV_ITEM`, `INV_END` | One bot's inventory snapshot: money, equipped items with durability, carried items, free and total slots. |
| `PROF_BEGIN`, `PROF`, `RECIPE`, `RECIPE_MISSING`, `PROF_END` | A bot's professions, known recipes (with their skill steps and order verdict) and learnable recipes. |
| `TOTEM`, `BLESSING`, `CHOICE`, `SERVICE` | The shaman totem loadout, paladin blessings, class choices, and what a bot can conjure or portal. |
| `LOOT_BEGIN`, `LOOT`, `LOOT_END` | One page of loot and roll history with the cursor for the next page. A single `TBM:LOOT` row also arrives live, outside any page, as each bot loots an item or casts a roll vote. |
| `ORDER_BEGIN`, `ORDER`, `ORDER_END` | The guild order list: each row is `TBM:ORDER\|<bot>\|<type>\|<itemId>\|<item>\|<have>\|<want>\|<state>\|<reason>\|<zone>\|<difficulty>\|<hours>\|<keep>\|<parent>\|<goldCap>\|<step>\|<need>\|<carry>\|<bring>`. `<type>` is `farm`, `craft`, `buy` or `enchant`; an enchant row's `<itemId>` is the enchant spell and `<item>` its name. `<reason>` is `-` while nothing needs explaining; a working farm row carries `deaths` after three deaths at one place moved its zone or route, until the bot reaches the zone. `<hours>` is `1`–`24` or `inf` (no time limit); `<keep>` is `keep` or `-`; `<bring>` is the comma-separated materials the player supplies, or `-`; `<carry>` is the count in the bot's bags and mailbox not delivered yet (`0` once the hand-off succeeded). |
| `ORDER_ACCESS` | The guild's bot rank and what it reaches: bank tabs, guild gold and whether you may change the rank. |
| `ORDER_STEPS_BEGIN`, `ORDER_STEP`, `ORDER_STEPS_END` | The on-demand step timeline of one order. |
| `ORDER_ENCHANTS_BEGIN`, `ORDER_ENCHANT`, `ORDER_ENCHANTS_END` | An enchant search result or the enchant catalogue a bot knows: `TBM:ORDER_ENCHANT\|<spellId>\|<name>\|<slot>\|<reqSkill>\|<verdict>\|<reagents>`, where `<reagents>` is `itemId:need:have` joined by `;` (`-` when the cast needs none) and `<verdict>` is `ok` or the reason token. |
| `ORDER_ITEMS_BEGIN`, `ORDER_ITEM`, `ORDER_ITEMS_END` | An item search result. |
| `ORDER_WHO_BEGIN`, `ORDER_WHO`, `ORDER_WHO_END` | A guild-wide craft or enchant search: `TBM:ORDER_WHO\|<kind>\|<id>\|<name>\|<quality>\|<slot>\|<reqSkill>\|<bots>`. An enchant row's `<id>` is the spell, `<slot>` its slot token and `<bots>` is `name:skill:have:need:busy` joined by `;`. |
| `ORDER_PREVIEW` | What an order would do, from the same planner the order uses: `TBM:ORDER_PREVIEW\|<bot>\|<kind>\|<itemId>\|<item>\|<want>\|<missing>\|<difficulty>\|<zone>\|<reagents>\|<minutes>\|<goldCap>\|<bring>`. `<minutes>` is the farm order's rough finish time (travel, work and delivery) or `0` when the order has no estimate. |
| `RUN`, `RUN_HERE` | The party's run status and the nearest plan on your map. |
| `RAID_LAYOUT` | Run status includes the bot count and uses `-` in the role fields so the released addon reads the count. The addon can display the placeholder as a tank. |
| `FEATURE`, `CONFIG_BEGIN`, `CONFIG`, `CONFIG_END` | The server's switches, and the result of a settings search. |
| `BOSSPLAN_STATUS` | `TBM:BOSSPLAN_STATUS\|<active 1\|0>\|<owner or ->\|<party area spells on 1\|0>\|<map you are inside, 0 outside>\|<bosses you changed>`: whether your plan is the one in use (the group leader's plan counts; `owner` names whose plan is used, `-` for nobody), whether the party's area-spell switch is on, and the counts the view's header needs. Sent before every `bossplan` answer. |
| `BOSSPLAN_INSTANCES_BEGIN`, `BOSSPLAN_INSTANCE`, `BOSSPLAN_INSTANCES_END` | The instances with bosses: `<map>\|<name>\|<d or r>\|<bosses>\|<changed by you>`; dungeons by level, then raids, then the rest. |
| `BOSSPLAN_BOSSES_BEGIN`, `BOSSPLAN_BOSS`, `BOSSPLAN_ADD`, `BOSSPLAN_BOSSES_END` | One instance: `BOSS` is `<map>\|<key>\|<name>\|<kill default\|adds\|boss\|custom>\|<aoe default\|none>\|<fear default\|never>\|<cc default\|never>\|<tank default\|here>\|<default kill adds\|tank>\|<kill reason ok\|multi\|noadds>\|<tank reason ok\|rows>\|<entries of a fight with several bosses, or ->`; each boss is followed by one `ADD` line per add and one for the boss itself (`<map>\|<key>\|<entry>\|<name>\|<own 1\|0>\|<place in your custom order, 0 = not listed>`). `multi` turns the whole kill order off, `noadds` only Custom, and tank reason `rows` turns Tank here off, because the boss's own rows place the tank. |
| `BOSSPLAN_ROW_BEGIN`, `BOSSPLAN_BOSS`, `BOSSPLAN_ADD`, `BOSSPLAN_ROW_END` | One boss again after a change; the view commits it at `ROW_END`. |
| `ACTION_TARGET`, `ACTION_PENDING` | A slow order (the `cmd loot\|open\|use\|gossip` tasks) resolved its target and was accepted: `ACTION_TARGET\|<intent>\|bot:<Name>\|<guid>\|<entry>` and `ACTION_PENDING\|<intent>\|bot:<Name>\|<seconds>\|<guid>`, sent before the result line. `<guid>` is the target's 32-hex server guid, the same text the order's reply `target=` field carries. |
| `ACTION_ACK`, `ACTION_ERR` | One answer to one request: what ran (with the scope and count) or why it did not. An order give's `ACTION_ACK` detail starts with its kind and, for a farm order, carries the same estimate sentence as its preview. |

The Turtle build's scout lines are not wired on Forever, so they never arrive.

## See also

- [Bot Commands Overview](README.md) for the `.bot` verbs the panels mirror.
- [Bot Panel](bot-panel.md) for the inspection and gear commands in text form.
