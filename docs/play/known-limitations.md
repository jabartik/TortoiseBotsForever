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

## Availability and switches

- **A fresh install is populated.** `TortoiseBots.Enable`, `TortoiseBots.Pool.Enable` (`TargetOnline = 20`) and `TortoiseBots.Bg.Enable` ship on, and the dungeon-finder fill (`AiPlayerbot.RandomBotLftEnabled`) ships on, so pool bots appear after the engine config is in place. An admin who wants a quiet server turns any service off; `TortoiseBots.Enable = 0` loads the module but stops the bots, leaves `.bot` unavailable and makes bot work refuse. A GameMaster can still read `.tb status` and `.tb version`.
- **The bot engine is a build option.** With `TORTOISEBOTS_SLICE1=OFF` the module has the session, the pool and the `.tb` commands, but no bot brain: `.bot` is unknown to the core and every engine command answers that the engine is not built in.
- **Player orders can be turned off.** `TortoiseBots.Player.Commands = 0` turns them off. Game Masters can still give orders. Players can still use `.bot version` and its aliases, `.bot features`, `.bot offers`, `.bot language` and `.bot raidchat`.

## Water

- **A bot can stay behind when you swim or wade.** In dungeons with water, such as Blackfathom Deeps, Wailing Caverns
  and Maraudon, a bot in your party sometimes stops at a rock or a bank while you go on. On the long swim through
  Blackfathom Deeps this still happens often. Wait a few seconds, then type `.bot summon <bot>` with its name to bring it
  to you. Before a hard fight near water, check that everybody is with you.
- **A far enemy can hold your bots back.** When you swim ahead and an enemy on the other side starts a fight, the bots can
  need up to two minutes to come. Clear the far side first, or bring them with `.bot summon <bot>` after the fight.
- **Fights under water are risky.** Bots swim up for air and can stay at the surface while you still fight below.
  Fight near the surface or on land where you can, and swim up when they do.
  A bot under a ceiling can still drown. Swim up and type `.bot summon <bot>` to bring it to you.

## Hard places when you lead the party

- **Stratholme, undead side, Slaughter Square.** The abominations keep coming before the healer can drink, so the party
  often dies here. Bring level 60 bots in good gear and plenty of mana and healing potions. A party of five bots that
  leads itself clears it. With a mage in the party, a player who leads can follow the skeleton steps in the
  [Stratholme undead guide](dungeons/stratholme-undead.md#baron-rivendare-when-you-lead).
- **A dead healer on the way back.** Living enemies can kill a healer twice on the same solo return. After the second
  death, the healer waits at the entrance. Type `.bot summon <bot>` when you are out of combat to bring the healer to you.
- **The first big room in Scholomance.** The groups stand close together, and one shot can wake two of them. A mage or
  another ranged bot who is attacked can also run too close to a sleeping group. Pull one group back into the corridor
  with `.bot pullback`, and wait until everybody has mana again.
- **Gandling in Scholomance.** He throws party members into the side rooms. After the fight, a bot can stay there and do
  nothing, and a healer who is alone there does not fight back. Look into the rooms, and type `.bot summon <bot>` when you
  are out of combat.
- **The ledges in Lower Blackrock Spire.** When you jump down, the healer can stay at the top and says that there is no safe
  way. Type `.bot summon <bot>` before the next fight.
- **Sludges on the orange side of Maraudon.** The tank steps out of poison and can reach your target late.
- **The tank needs a moment in a big pack.** He usually hits your target within four seconds. In very big packs, such as in
  Stratholme or Lower Blackrock Spire, it can be eight. Give him that time before you use your strongest attacks.

## Features that are not on ForeverCore yet

| Missing | What to do instead |
| :--- | :--- |
| Full raid runs | The [dungeon reference](dungeon-reference.md#raid-plans) lists every raid route as a draft. Some fights have [boss rules](boss-tactics.md#raids). |
| Turtle custom raids, dungeons, spells and races | None of that content exists on the Forever client. |
| An unattended boss trip | Solo free bots never pick a boss destination: it needs a party that can fight a boss. Bots do travel for grind spots, towns, vendors, repairs, a class trainer, the auction house when there is business there and a mailbox with mail worth collecting, and to a herb or ore node when `TortoiseBots.World.Professions = 1`. |
| Traveler's Tents and the Turtle camp kit | Bots camp with WoW Forever campfires instead: they light one at a camp spot and sit at the fires they pass (see [Camps](../server/settings/world-population.md#camps-aiplayerbotconf)). |
| Offline auction buying on a fresh install | The offline buyer is off by default (`AiPlayerbot.AhBot.Buyer.Enabled`). When enabled, it buys out eligible listings while the seller and any bidder are offline. It skips pool bot listings unless `AiPlayerbot.AhBot.Buyer.IncludeBotListings = 1`. With `AiPlayerbot.AhBot.Buyer.BidAgainstPlayers = 1` it can bid while the seller is online, but still skips a listing with an online bidder. If a purchase cannot be confirmed, the buyer stops until restart. |
| Adopting old bot accounts | The Forever pool creates and resets its own characters; it does not take over accounts or characters it did not make. (Eligible level-60 pool bots can create level-1 lineage alts.) |
| Arenas | Battleground fill covers Warsong Gulch and Arathi Basin, Alterac Valley when `av` is added to `TortoiseBots.Bg.Maps`, and the random battleground queue when `random` is added and every map of the core's list is listed too; it all runs only when `TortoiseBots.Bg.Enable = 1`. Arenas are not filled. |
| General chat and language-model conversation | Bots do not speak in trade, general or city channels and do not hold model-driven conversations; the broadcast suggestion engine, its text tables and the language-model bridge are not built. A waiting bot LFG crew can post in LookingForGroup and answer whispers with `AiPlayerbot.BotLfgGroups = 1` and `AiPlayerbot.BotLfgChat = 1`. Crew formation is off by default (see [Dungeon & battleground queues](../world/queues.md#bot-formed-lfg-crews)). Local `/say` suggestions and role-play lines are opt-in with `TortoiseBots.Chat.Suggest` and `TortoiseBots.Chat.Rpg`, and short battle calls with `TortoiseBots.Chat.Say` (all off by default). |
| Engines that use game objects through the old use packet, item casts without an owned item, and the old taxi/transport model | The host provides its own flight, ride, fishing, lockbox, profession errands, multi-user object use and the follow through a party mage's portal where it needs them. |

The `not ported yet` list also covers internals with no player-visible switch: the 1.12 packet tables (plain-emote packets among them), random item properties, keyring/bank slot assumptions, creature/game-object loot as a public member, talent-spec tables, and the old pool, hire, claim and guild-order stores. A server admin can see which ones the engine actually reached with `.tb unported`; the first reach also writes one `TortoiseBots: not ported yet: ...` line to the server log. Bot reply lines are not in that list: their table ships with the module and is read when `TortoiseBots.BotTexts.Enable = 1`.

## Timers and behaviour you will notice

| Situation | What happens | What to do |
| :--- | :--- | :--- |
| You log out or lose your connection | Automatic return of your own `.bot add` bots is off by default. A positive `TortoiseBots.Player.ReturnBotsMinutes` allows your own party bots to rejoin after a lost connection if you log back in on the same character within that many minutes. Either way your own characters that you brought in with `.bot add` log out with you at once and leave the party; a bot-led run they made ends. A hired companion waits `TortoiseBots.Slice.MasterGraceSeconds` (300 s; `AiPlayerbot.HireDisconnectGracePeriod` when that is shorter) for you to come back; `0` sends it away at once. | If your bots are offline, use `.bot add <Name>` for each bot, then `.bot summon <Name>` for a bot that is elsewhere. `.bot run start <plan> from step <N>` to go on with a run. |
| The server stops normally while you are in a dungeon with your bots | After the restart you have no party; each `.bot add` joins a bot that can stand in its own copy of the same dungeon or later at the entrance outside, and the chat line says so. `.bot summon <Name>` is refused (`already-on-map`) while it stands in another copy of the same map. After a crash the party is kept and `.bot add` alone brings your bots back beside you. | The bot must leave that copy before `.bot summon <Name>` can bring it to you; walking into another dungeon brings your bots along. |
| A pool or autonomous bot is left alone in a dungeon or raid | After `AiPlayerbot.AbandonedInstanceGraceSec` (90 s; `0` disables) it leaves its bot-only party, is revived if dead, and returns to its home bind. A party with no real player is disbanded over the same grace, except bot-only parties formed explicitly with `.tb party` (kept until disbanded or a real player joins or leaves). A bot stays with a real player who is online. If the player logs out, the bot waits for the longer of the instance grace and the logout grace. | Nothing; the instance copy is freed. |
| You walk into a dungeon ahead of your bots | Followers more than 40 yards from the outside entrance stay outside on ordinary entry. After combat, a system message names eligible followers that are still outside. | Use `.bot summon` to list up to eight of your online alts or hires who are away. Use `.bot summon <Name>` to bring one bot. |
| You walk out of a dungeon with bots still inside | Your owned bots follow you out on their own. A remotely commanded bot stays in the instance, and a run's party stays with the run. | `.bot summon <bot>` remains the manual fallback. |
| You release after dying in a five-player dungeon you lead | Your bots wait in your copy while you are a ghost and for ten minutes after you revive outside. Logging out, entering another instance, changing leader, changing to a raid, or giving a summon or follow order ends the wait. | Return to the same copy and your bots follow again. |
| A commanded bot, or a bot in your party, dies in a dungeon | After `TortoiseBots.Slice.DeadBackstopSeconds` (180 s), an eligible bot can release and revive inside at a known entrance. In your own party it also needs 60 seconds without a fight and waits during a boss encounter. A pending raise, a raise being cast on it (at most 15 seconds past the bound), or a run that is handling the bot's return can delay release. A dead party bot left on another map keeps its brain and releases by the normal rule. | Raise it with `.bot revive <bot>` while you are alive and out of combat. |
| You summon the same bot twice | The second summon waits out `AiPlayerbot.OwnedBotSummonCooldown` (300 s). A GameMaster is not held by the wait. | Wait, or walk to the bot. |
| You summon a bot that is dead, in combat, or in another instance | The summon service refuses; the reason comes back as a code in the `.bot summon` reply (`dead`, `in-combat`, `not-in-group`, ...) and the same switches that open it for an invite open it here. The reply tells you what to do if the bot is dead; a released ghost far from you with no enemy near you and not in an instance is brought and raised by `.bot revive`'s rules. | Raise a dead bot with `.bot revive <Name>`, wait until it is out of combat, turn on the matching `OwnedBotSummon*` switch, or enter its instance. |
| A bot does not answer your meeting stone or ritual | It answers only when it is yours (for an owned bot or a hire), you have it selected, or (nothing selected) it is in your party; and only when a meeting stone, innkeeper or `AiPlayerbot.NonGmFreeSummon` route applies. A dead or fighting bot refuses. | Select the bot before using the object, stand at a meeting stone, or turn on `AiPlayerbot.NonGmFreeSummon`. |
| You revive a bot | Revive is out of combat on both sides and needs you alive; revive has its own per-bot wait, set by the same setting as summon; a battleground and a hardcore realm refuse it for everybody. | Leave combat and wait the number of seconds shown in the reply. Use `.bot revive <bot> here` to bring the bot too, once both waits have ended. |
| A bot ignores a training dummy | A free bot skips training dummies when choosing an enemy or a place to grind. | An explicit attack order (a commander's `attack`, the bench's dummy trial) or a `pull` order still attacks one. |
| A bound (commanded) pool bot | The pool stops counting it and never logs it out; the account stays in use until the binding ends. | End the binding to return the bot to the pool. |
| A waiting bot LFG crew | With `AiPlayerbot.BotLfgGroups = 1` and `AiPlayerbot.DungeonSelfClear = 1` it waits `AiPlayerbot.BotLfgFillAfterMinutes` (10 by default) for a player; then a bot takes the open slot and that bot-only group is released two minutes later. A crew a player joined stays until the player leaves. | Whisper the leader `inv`, or form your own group with `.bot lfg join <dungeon id> <role>`. Use `tank`, `healer` or `dps` for the role. |
| A bot passes a herb or ore node | On by default (`TortoiseBots.World.Professions = 1`): a free bot and a commanded bot both put a node within reach on their loot list and harvest it with their own gathering skill and tool, while a bot without either leaves it alone. A chest, a quest object and an ordered loot stay the player's. | Turn the same setting off to stop automatic gathering. An ordered gather still works. |
| The pool is reset | Only at world startup, and only with `TortoiseBots.Pool.Reset`. `.reload config` never starts one and there is no live reset command. | Restart the world. |
| A bot leaves your party | With `AiPlayerbot.AltBots = 1` your own alt starts playing on its own, and with `TortoiseBots.AltBots.LevelZone = 1` (the default) it is moved once to a fitting zone's graveyard when it stands outside its level band; otherwise your alt keeps following you, and a free bot goes back to its own life. | `.bot logout <Name>` for an alt you no longer want. |
| The engine is not built in | `.tb engine <bot> on` refuses with `the engine is not built in`; every engine command answers the same. | Rebuild with `TORTOISEBOTS_SLICE1=ON`. |

## What bots cannot do

- The [player-tank guide](dungeon-run-leader.md#player-tank-guide) is off by default (`TortoiseBots.Run.PlayerTankGuide`). It lets you tank while the run guides you.
- Bot-led runs marked `Proven` in the [dungeon reference](dungeon-reference.md) have finished the listed route. The listed results are for bot-led parties.
- Share player control of a player-tank guide. Guide messages and player controls belong to the tank.
  The server console and scripts keep their usual controls.
- Start a player-tank guide with bots commanded by another player. The refusal names their commander.
- In a dungeon or raid, bots can follow across up to 15 yards of magma if the route ends on dry ground and they have enough health. Otherwise they can wait at the edge.
- Turn the character **you are playing** into a bot. Bots are separate sessions on your account or free bots the server runs.
- Hold a conversation with a player. Bots answer orders and known questions, and can send short calls and suggestions when enabled.
- Run a raid like a five-player dungeon. Enabling `AiPlayerbot.DungeonRunRaid` lets you try draft raid routes.
  Raid runs are off by default. Some raid boss rules work outside a run. See [Boss tactics](boss-tactics.md#raids) for their settings.
- Play on the opposite faction's side of a battleground queue. Warsong Gulch's flags, Arathi Basin's nodes and (when `av` is enabled) Alterac Valley's towers and graveyards are played; Alterac Valley's tactics can be turned off with `TortoiseBots.Bg.Av.Tactics = 0`.
