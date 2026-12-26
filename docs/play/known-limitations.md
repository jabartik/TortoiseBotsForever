---
id: play-known-limitations
title: Known Limitations & Quirks
category: play
summary: What the ForeverCore build does not do yet, which Turtle WoW features are absent, and the behaviour you should expect from the switches and timers.
tags: [limitations, non-goals, quirks, engine, port]
relates_to:
  - play-getting-started
  - play-dungeons-and-raids
  - server-bot-pool
---

# Known Limitations & Quirks

TortoiseBots on **ForeverCore** is a port of the Turtle WoW module. The bot engine is large and most of it runs, but some services of the old build are not connected to ForeverCore yet. This page lists what is missing, what is deliberately different, and the timers you will notice.

## The two switches first

- **A fresh install is populated.** `TortoiseBots.Enable`, `TortoiseBots.Pool.Enable` (`TargetOnline = 20`) and `TortoiseBots.Bg.Enable` ship on, and the dungeon-finder fill (`AiPlayerbot.RandomBotLftEnabled`) ships on, so pool bots appear after the engine config is in place. An admin who wants a quiet server turns any service off; `TortoiseBots.Enable = 0` loads the module but stops the bots, leaves `.bot` unavailable and makes bot work refuse. A GameMaster can still read `.tb status` and `.tb version`.
- **The bot engine is a build option.** With `TORTOISEBOTS_SLICE1=OFF` the module has the session, the pool and the `.tb` commands, but no bot brain: `.bot` is unknown to the core and every engine command answers that the engine is not built in.
- **Players can lose `.bot`.** `TortoiseBots.Player.Commands = 0` leaves most `.bot` commands to GameMasters. Players can still use `version` (and its aliases), `features`, `offers`, `language` and `raidchat`.

## Features that are not on ForeverCore yet

| Missing | What to do instead |
| :--- | :--- |
| Boss rules for Molten Core, Blackwing Lair, Onyxia's Lair and Zul'Gurub | The fight strategy starts, but no boss rule fires yet; fight these with your own calls. Naxxramas and Ahn'Qiraj ship rows (see [Boss Tactics](boss-tactics.md)). Universal reactions (bomb runout, dragon flank, spread, Four Horsemen rotation, hazard step-out) exist behind `AiPlayerbot.RaidReactions`, off by default. `.bot raid tankface` and `.bot raid douse` work as player orders (see [Party Actions](commands/party-actions.md#raid-tactics)). |
| Turtle custom raids, dungeons, spells and races | None of that content exists on the Forever client. |
| An unattended boss trip | Solo free bots never pick a boss destination: it needs a party that can fight a boss. Bots do travel for grind spots, towns, vendors, repairs, a class trainer, the auction house when there is business there and a mailbox with mail worth collecting, and to a herb or ore node when `TortoiseBots.World.Professions = 1`. |
| Traveler's Tents and the Turtle camp kit | Bots camp with WoW Forever campfires instead: they light one at a camp spot and sit at the fires they pass (see [Camps](../server/settings/world-population.md#camps-aiplayerbotconf)). |
| The offline auction-house buyer (`AiPlayerbot.AhBot.Buyer.*`) | Off by default. When on, the seller buys players' listings out below TB's fair price (bids only with `Buyer.BidAgainstPlayers = 1`, and never pool bots' listings unless `Buyer.IncludeBotListings = 1`). A listing is only bought while its poster and any bidder are offline, a listing that does not match the database, or whose purchase the database does not confirm, is out of the house until the next server start (after an unconfirmed purchase the buyer also stops until then), and the scan reaches a few hundred listings a cycle, so a busy house is worked through over several cycles. The organic bot buyer still runs when `TortoiseBots.World.Auction = 1` and `AiPlayerbot.AhMarketBuyer = 1`. |
| Adopting old bot accounts | The Forever pool creates and resets its own characters; it does not take over accounts or characters it did not make. (Its level 60s do roll level-1 lineage alts.) |
| Arenas | Battleground fill covers Warsong Gulch and Arathi Basin, Alterac Valley when `av` is added to `TortoiseBots.Bg.Maps`, and the random battleground queue when `random` is added and every map of the core's list is listed too; it all runs only when `TortoiseBots.Bg.Enable = 1`. Arenas are not filled. |
| General chat and language-model conversation | Bots do not speak in trade, general or city channels and do not hold model-driven conversations; the broadcast suggestion engine, its text tables and the language-model bridge are not built. A waiting bot LFG crew is the one exception: its leader posts in LookingForGroup and answers a whisper when `AiPlayerbot.BotLfgChat = 1` (see [Dungeon & battleground queues](../world/queues.md#bot-formed-lfg-crews)). Local `/say` suggestions and role-play lines are opt-in with `TortoiseBots.Chat.Suggest` and `TortoiseBots.Chat.Rpg`, and short battle calls with `TortoiseBots.Chat.Say` (all off by default). |
| Engines that use game objects through the old use packet, item casts without an owned item, and the old taxi/transport model | The host provides its own flight, ride, fishing, lockbox, profession errands, multi-user object use and the follow through a party mage's portal where it needs them. |

The `not ported yet` list also covers internals with no player-visible switch: the 1.12 packet tables (plain-emote packets among them), random item properties, keyring/bank slot assumptions, creature/game-object loot as a public member, talent-spec tables, and the old pool, hire, claim and guild-order stores. A server admin can see which ones the engine actually reached with `.tb unported`; the first reach also writes one `TortoiseBots: not ported yet: ...` line to the server log. Bot reply lines are not in that list: their table ships with the module and is read when `TortoiseBots.BotTexts.Enable = 1`.

## Timers and behaviour you will notice

| Situation | What happens | What to do |
| :--- | :--- | :--- |
| Your master character logs out | After a lost connection your own `.bot add` bots that were in your party are added again when you log back in on the same character within `TortoiseBots.Player.ReturnBotsMinutes` (default 10; `0` switches it off). A logout brings none back. Either way your own characters that you brought in with `.bot add` log out with you at once and leave the party; a bot-led run they made ends. A hired companion waits `TortoiseBots.Slice.MasterGraceSeconds` (300 s; `AiPlayerbot.HireDisconnectGracePeriod` when that is shorter) for you to come back; `0` sends it away at once. | After a logout, or a longer absence, `.bot add` your bots again (`.bot summon` one that is elsewhere). `.bot run start <plan> from step <N>` to go on with a run. |
| A pool or autonomous bot is left alone in a dungeon or raid | After `AiPlayerbot.AbandonedInstanceGraceSec` (90 s; `0` disables) it leaves its bot-only party, is revived if dead, and returns to its home bind. A party with no real player is disbanded over the same grace, except bot-only parties formed explicitly with `.tb party` (kept until disbanded or a real player joins or leaves). A bot stays with a real player who is online; one who logged out is waited for `TortoiseBots.Slice.MasterGraceSeconds` (300 s) if that is longer than the grace, in a dungeon or raid too. | Nothing; the instance copy is freed. |
| You walk out of a dungeon with bots still inside | Your owned bots follow you out on their own. A bot you command remotely stays with your commander, and a run's party stays with the run. | `.bot summon <bot>` remains the manual fallback. |
| A commanded bot, or a bot in your party, dies in a dungeon | Its body waits `TortoiseBots.Slice.DeadBackstopSeconds` (180 s); if nothing raises it, it releases and returns at the entrance. | Raise it with `.bot revive <bot>` while you are alive and out of combat. |
| You summon the same bot twice | The second summon waits out `AiPlayerbot.OwnedBotSummonCooldown` (300 s). A GameMaster is not held by the wait. | Wait, or walk to the bot. |
| You summon a bot that is dead, in combat, or in another instance | The summon service refuses; the reason comes back as a code in the `.bot summon` reply (`dead`, `in-combat`, `not-in-group`, ...) and the same switches that open it for an invite open it here. A dead bot is told what helps; a released ghost far from you with no enemy near you and not in an instance is brought and raised by `.bot revive`'s rules. | Raise a dead bot with `.bot revive`, wait until it is out of combat, turn on the matching `OwnedBotSummon*` switch, or enter its instance. |
| A bot does not answer your meeting stone or ritual | It answers only when it is yours (for an owned bot or a hire), you have it selected, or (nothing selected) it is in your party; and only when a meeting stone, innkeeper or `AiPlayerbot.NonGmFreeSummon` route applies. A dead or fighting bot refuses. | Select the bot before using the object, stand at a meeting stone, or turn on `AiPlayerbot.NonGmFreeSummon`. |
| You revive a bot | Revive is out of combat on both sides and needs you alive; the same bot has the same wait as a summon (`AiPlayerbot.OwnedBotSummonCooldown`, 300 s); a battleground and a hardcore realm refuse it for everybody. | Leave combat, wait out the reply's seconds, or use `.bot revive <bot> here` to raise and bring it in one step. |
| A bot ignores a training dummy | A free bot never picks a training dummy (a creature named Training, Target or Boss Dummy that cannot move, or Forever's dummy entries 176443, 177469, 5652, 4952 and 16211) as an attacker, a target or a grind target: dummies do not die, and a bot that latched onto one stood there for good. | An explicit attack order (a commander's `attack`, the bench's dummy trial) or a `pull` order still attacks one. |
| A bound (commanded) pool bot | The pool stops counting it and never logs it out; the account stays in use until the binding ends. | End the binding to return the bot to the pool. |
| A waiting bot LFG crew | With `AiPlayerbot.BotLfgGroups = 1` it waits `AiPlayerbot.BotLfgFillAfterMinutes` (10 by default) for a player; then a bot takes the open slot and that bot-only group is released two minutes later. A crew a player joined stays until the player leaves. | Whisper the leader `inv`, or form your own group with `.bot lfg join`. |
| A bot passes a herb or ore node | On by default (`TortoiseBots.World.Professions = 1`): a free bot and a commanded bot both put a node within reach on their loot list and harvest it with their own gathering skill and tool, while a bot without either leaves it alone. A chest, a quest object and an ordered loot stay the player's. | `TortoiseBots.World.Professions = 0` stops the sweep; an ordered gather still works. |
| The pool is reset | Only at world startup, and only with `TortoiseBots.Pool.Reset`. `.reload config` never starts one and there is no live reset command. | Restart the world. |
| A bot leaves your party | With `AiPlayerbot.AltBots = 1` your own alt starts playing on its own, and with `TortoiseBots.AltBots.LevelZone = 1` (the default) it is moved once to a fitting zone's graveyard when it stands outside its level band; otherwise your alt keeps following you, and a free bot goes back to its own life. | `.bot logout` an alt you no longer want. |
| The engine is not built in | `.tb engine <bot> on` refuses with `the engine is not built in`; every engine command answers the same. | Rebuild with `TORTOISEBOTS_SLICE1=ON`. |

## What bots cannot do

- Run a dungeon with a real player as the tank unless the [player-tank guide](dungeon-run-leader.md#player-tank-guide) is enabled (`TortoiseBots.Run.PlayerTankGuide` is off by default).
- Share player control of a player-tank guide. Guide messages and player controls belong to the tank.
  The server console and scripts keep their usual controls.
- Start a player-tank guide with bots commanded by another player. The refusal names their commander.
- Use the hunter **Summon Hawk** spell (`AiPlayerbot.HunterSummonHawk = 0`). It stays off because a fault in the server core can crash the server.
- Follow you across magma in a dungeon or raid. A bot refuses even a narrow strip with no dry way round (Molten Core, Blackrock Depths, Blackrock Spire, Ragefire Chasm) and joins you again when you come back to its side.
- Turn the character **you are playing** into a bot. Bots are separate sessions on your account or free bots the server runs.
- Hold a conversation with a player. They answer orders and known questions, and can send short calls and suggestions when enabled.
- Run a raid as it runs a five-player dungeon. `.bot run start` refuses a raid group unless the server sets `AiPlayerbot.DungeonRunRaid = 1` (off by default), and not every raid has boss rules yet (see the table above).
- Play on the opposite faction's side of a battleground queue. Warsong Gulch's flags, Arathi Basin's nodes and (when `av` is enabled) Alterac Valley's towers and graveyards are played; Alterac Valley's tactics can be turned off with `TortoiseBots.Bg.Av.Tactics = 0`.
