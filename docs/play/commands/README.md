---
id: play-commands
title: Bot Commands Overview
category: play
summary: The channels that command bots on ForeverCore, the player `.bot` verbs, the addon channel and the GameMaster `.tb` host commands.
tags: [commands, player-controls, cli]
relates_to:
  - play-commands-party-actions
  - play-commands-commander
  - play-commands-roster-and-hiring
  - play-commands-bot-panel
  - play-commands-whispers
  - play-commands-addon
  - play-commands-los-query
  - play-commands-bot-snapshot
  - server-admin-commands
---

# Bot Commands Overview

This page is the index of the command surfaces the Forever build actually has. Everything here is live on the Forever server; Turtle-only words are named where you would look for them.

## Control channels

| Channel | How you use it | What it carries |
| :--- | :--- | :--- |
| **`.bot` chat** | Typed in chat or bound to a macro | Ownership, movement, the party toggles and the panel verbs listed below. Handled by the module's player entry. |
| **Whisper or party chat** | `/w <BotName> <words>`, or the same words in the bot's party | The bot's own command list (loot, vendors, quests, strategies, training), the bank words (`bank`, `gbank`/`gb`), and, on a server that enables them, the multi-user object words (`use <object>`, `ritual <name>`, `soulstone [name]`) and a guildless player's request to join a bot-run guild. See [Whisper Commands](whispers.md). |
| **Addon (TBM channel)** | The TortoiseBotsForeverManager addon | Party-wide orders (`action`), roster, inventory, behaviour, blessing, choice, totem, service, loot history, guild orders and run status. See [Addon](addon.md). |
| **`.tb` console** | A GameMaster in chat, or the server console | Host commands: bot login and group, pool, plans and runs, orders, gear, talents, traces and test helpers. A player may also use `.tb order`, `.tb role`, `.tb lfg`, `.tb party` (read-out), `.tb master` and `.tb pet <bot> order` for their own bots, and `.tb los`; other `.tb` words answer GameMaster-only. |

Automatic ritual help is on by default. Use the altar yourself to start it. Help ends when the ritual finishes or a group
member enters combat. Summoning portals use nearby helpers and exclude the summon target. See [Filling an object you use](whispers.md#filling-an-object-you-use).

When enabled, `say it` in whisper or party chat has a separate 10-second cooldown per bot. Repeats during that cooldown are rejected before selecting a chat reaction. See [Whisper Commands](whispers.md).

Temporary bot kit items cannot be mailed, traded, banked or auctioned.

Names in `position <name> set` cannot contain an equals sign, a caret, a comma, or a greater-than sign.

### `.bot action` and the addon's `action` verb

`action <intent>` is one executor with two surfaces: the addon channel (the Fight, Camp and Party panels send it) and a typed `.bot action <intent>` in chat. Both answer with the same `TBM:ACTION_ACK|...` / `TBM:ACTION_ERR|...` line, which is what TB prints in chat for the typed form.

The orders the server runs this way are: `attack`, `stop`, `follow`, `stay`, `flee`, `guard`, `stance`, `engage`, `rebuff`, `interrupt`, `pull`, `pullback`, `end pull`, `come`, `hold`, `comestay`, `free`, `focus skull`, `cc <mark> [bot]`, `cc clear [bot]`, `aoe`, `loot`, `auto cc`, `sap`, `corpse run`, `ready`, `campfire`, `release`, `repair`, `sell`, `learn`, `rest`, `drink`, `eat`, `use`, `trade`, `raid status`, `raid tankface` and `raid douse`. A parseable intent the server does not run answers one `TBM:ACTION_ERR` line with its reason (the `raid custom` intents, for example).

A movement order such as `come` ends the bot's meal and starts the ordered walk when the route is clear.
With `follow`, bots walk to the pier, board a stopped boat or zeppelin when in reach and can catch up if they miss it.
Bots that lose their place aboard wait until you are on firm, dry ground and there is a checked landing, even if they can see you.
Bots leave a stopped boat or zeppelin only for checked dry ground within 100 yards, even while you are walking or running.
If you jump off while the ship is moving, your bots stay aboard and can catch up once you reach dry ground.
New movement orders, stays, guards, passive mode and holds or placements end pending ship landing recovery, as does stopping follow.
Changing who commands the bot, ordering `fly` or starting a flight with `taxi` also ends that recovery.
Nearby ship landing recovery applies only when the bot follows its bound player.
After leaving, bots already at the dry goal resume following. Otherwise they check for a complete dry path every second, then every three seconds once catch-up is due after five seconds or ship departure.
When catch-up is due and the bot follows another group member, it resumes ordinary follow and its usual water-entry checks.
A successful catch-up clears any pending ship landing recovery.
At a boat stop with a known pier, bots outside boarding reach try a dry walk of up to 60 yards to that pier.
They retry a refused walk after three seconds while the boat stays stopped and get fresh tries as they come closer.
At other stops, they get up to four tries and get four fresh tries if you step off and board again.
They retry if the walk ends short, is interrupted, or makes no progress for three seconds.
They stand up and run toward the boarding point when a dry path gets them closer. Otherwise they wait on the pier.
A blocked moment interrupts the walk without spending a try.
When bots remember where you stood on the pier, their walk toward the ship ends within 2.5 yards of that spot's height or the deck height.
At Booty Bay and Ratchet, bots at the dry pier edge can board from up to 50 yards away and 3.5 yards above or below you
after approaching the pier, if neither of you is fighting.
Companions pay no fare on any leg when following your flight. If the companion logs out during the flight, it resumes only the leg it had started. You can still order a flight.
Bots farther than 300 yards from the flight master cannot start walking there to board your flight.
They board your whole booked route to its last stop, not only the next stop.
After boarding they ignore that flight and follow your next one after you land.
Your landing ends their chance to board. If you change maps, companions finish any flight already underway and then catch up.
Free bots still choose their own flights.
Bots can trade while eating or drinking. A warlock's automatic stone service waits until the meal ends.
Bots check every open loot roll at each voting interval, even while eating or drinking. The Loot tab shows votes the game accepted.
Bots pass when they cannot take the item, and tell you why if you ordered need or greed. Items that fit in existing stacks can still be rolled on.

- Clear your target to order a long buff for eligible group members. [Cast orders](whispers.md#training-spells-and-strategies)
- `rebuff` reports when automatic buffing is off. [Party actions](party-actions.md#addon-action-buttons)

In a five-player dungeon you lead, a pull order takes priority over an enemy you opened on yourself.

See [Swimming with the party](../dungeons-and-raids.md#swimming-with-the-party) for swim poses, following in combat,
swim retries and surface formations.
In a dungeon or raid you lead, a bot stuck off the walking mesh can walk toward you in checked legs of up to 15 yards.
It checks the floor, doors, sight and hazards along each leg, including harmful clouds at the landing.
Between fights in a five-player dungeon you lead, bots finish each checked leg of a long route before moving into formation.
If a leg cannot start, bots can still repair stair paths, follow your recorded trail and warn you if they need to wait.
In a dungeon you lead, a follower outside its free range retries a refused walk within three seconds while you stand still.
On stairs, a follower already where the height data misses the floor can use a complete route over the walking mesh.
The same checked route can start up to two yards below a stair tread when the floor and walking mesh agree.
Movement diagnostics name waits for the next retry, a hold, a missing formation, or a shut door at the edge of a hold.
A follower can take the checked part of a complete route when the first gap is at least three yards ahead.
It can use the walking mesh to pass a floor lookup miss and stop before a later gap.
It stops a yard short and checks for enemies, doors and hazards.
At the same spot or with a gap at its feet, the follower looks for a reachable point on your route at or after its last step.
Solid walls and floors block the join.
A follower who loses footing keeps its last safe spot and can return there if it has no floor beneath it and its recovery walk cannot start or stalls.
After ten seconds without progress, separated followers in a five-player dungeon you lead try a checked rescue from scratch and
keep checking other routes if it fails.
If the rescue fails and you are more than one yard below the follower, a bot that has yet to walk a checked part of the refused
route can retrace up to eight yards to its last level spot, checking each step for shut doors, hazards and sleeping enemies.
Followers on dry ground also update that spot during fights so they can return to it after combat.
Once a follower starts along your recorded steps, it checks and walks the next section as soon as the current one ends.
Returning followers check for idle enemies along the available path and report a blocked return in party chat.
The healer resumes following you after ten seconds without getting two yards closer to the body or casting the resurrection.
Buff walks wait if they would take a distant follower farther away.
Between fights in five-player dungeons you lead, bots check the ground both ways before taking a formation place.
Formation and spacing destinations more than one yard above you need a step you walked within five yards sideways and one yard of the same height, including when a route shifts the destination.
Formation height checks and the return to the last level spot also apply while you wade in shallow water.
When a walk is blocked, a follower tries checked steps from your route and waits if it finds no safe step.
After you stand for a second, bots within 10 yards on your floor take at most one place and may step aside once by up to two yards.
They follow again when you move more than 1.5 yards. A fight, hazard escape or movement order lets them choose a new place.
When no route is found, bots can wait up to a second before checking again.
In a five-player dungeon you lead, a follower first tries nearby entries on your recorded swim.
One clear sight line is enough for the short entry. The follower then checks each leg in order, up to 12 yards at a time.
Once on your route, a follower can rejoin at the next reachable swim point if it drifts away.
Between fights, a follower can swim to a nearby point on your route if the next leg is blocked, even just after joining.
It checks a straight swim to you when you are in sight or there are no swim points left ahead.
After a straight swim, it counts the latest visible point ahead within three yards of where it arrived.
If there is none, or the swim was cut short, it counts consecutive points within three yards of the leg it swam.
After 10 seconds without 2 yards of progress, it can retry past a blocked leg or try a water entry.
In your dungeon party, a bot swimming or at the surface steps aside only where it can see you and its starting point.
Once you are ashore, dry followers walk to you when they can and keep using points ahead until they reach the last swim
point or a later dry step.
Swimming followers can take your checked shore exit once their current swim leg ends, even if your last swim point is hidden.
After a swim shortcut, they go straight to that exit when the way is clear.
A follower joining your recorded swim in several legs uses the same entry checks until it reaches the point it chose.
If those checks fail, the follower can try a later point and drops the refused point if the retry finds no way forward.
The wait still counts while you fight if the bot is out of combat and has an active swim track.
Within follow range and in sight, the bot stops beside you. It tries an entry there only if you are in water deep enough
to swim and the bot still needs to enter it.
Between fights, a follower can replace a long walking route to your edge of the pool with a clear swim.
A follower on the bank can join a newer point within eight yards if it is over three yards closer than the first pending wet point.
Away from your recorded route, a follower can use a complete walk or clear wade to join it, even past 5 yards.
Beside your recorded route, a follower checks the next point toward you and can try later points if rock blocks its sight.
Once on your route, it takes later points or waits for a retry. A safe ground route to you takes priority.
It keeps the latest 120 points even after you leave the water and clears them once it catches up and can see you.
If you are still swimming, your current position becomes the first point of the fresh route.
It can still use a nearby swim point to enter the water while it stands ashore.
It checks floor and water at your recorded height, so it can pass under low rock and enter shallow or deep water from just above the surface.
Followers walk through shallows and refuse deep water between dry steps.
If the leg crosses deep water and your recorded step ends in water, they swim the whole leg.
When a recorded step is refused, the movement trace records the point and the reason.
After crossing a dry island, the follower resumes your swim from the new shore.
For five seconds after you enter deep water, dry followers within 20 yards of your edge head only to that edge.
They dive when you are more than four yards past it and the entry is clear, even when the ordinary route is short.
If the straight walk is blocked, they can take a normal route of up to 25 yards to the edge before diving.
The walk to the edge checks for harmful clouds at the landing.
The edge is recorded only where you stand out of liquid and the floor is at or above the liquid level.
After the first five seconds, followers still try your recent entry if their route is missing or over 1.5 times
the direct distance. A stay order takes priority.
A follower still on land stops its dive if it has been hit recently, an enemy is in reach, or you leave the water.
A follower past the edge finishes at the point checked when the dive started.
It also finishes the dive if you change maps while it is in the air.
Bots skip or stop a dive after you when their follow target is another party member.
If the walk to the edge would wake idle enemies, the bot skips the dive and waits out the first five seconds.
A rescue swim checks the distance to you every three seconds and chooses again if the gap is greater than when the swim began. Coming up for air still takes priority.
In a bot-led dungeon between fights, a follower stuck in water for four seconds can retrace the lead's swim to shore.
On a slope, a stalled follower can join a nearby track the lead bot walked and follow it at the recorded height.
With water tracking enabled, a bot above you in the same pool can swim down to within about 5 yards if the way is clear.
If the direct swim is blocked, the bot can swim to a reachable point on your recorded route while you stay still.
It stays near you until its breath runs low, then comes up for air and waits for a full breath before following again.
It resumes ordinary follow after three interrupted return dives or ten seconds without getting two yards closer
to the return point.
In five-player dungeons you lead, bots with less than 20 seconds of air swim straight up even if follow stalls.
After the first five seconds, if neither the dive nor the recorded route gives a move, ordinary follow and the swim
retry can start on the same turn.
An underwater follower whose dry party member is up to 60 yards away straight, but whose path is over twice as long, swims up to the surface and straight to a walkable edge at most two yards above the water before following on foot. It looks toward the party first and tries again after 3 seconds once the bot or the party member moved more than 5 yards. A formation station, loot or a new follow order waits while a climb-out runs, for at most 10 seconds.
Formation, loot and moving into range wait while a swimming party bot climbs out where you just did. A follow order given during the climb takes effect when it ends. The `free` order still changes its movement mode, which takes effect ashore.

When you lead a dungeon on foot, bots use formation spots more than two yards above or below you only if there is a short, complete walk back to you. Otherwise they aim for your position.
In five-player dungeons you lead, an idle enemy can block a follow or formation walk if it can see the bot within waking range, including across stairs or an open gallery.

## Player commands (`.bot`)

The `potions` behavior switch controls automatic mana potion and Dark Rune use in [combat](../../classes/overview.md#combat-mana-recovery).
Level-60 raid healers also use [wound and target checks](../../classes/overview.md#raid-healing) to save mana in combat.

| Command | What it does | Documented in |
| :--- | :--- | :--- |
| `.bot help` | Prints usage lines for the player commands in chat. | [Bot Panel](bot-panel.md) |
| `.bot version` (also `v`, `about`, `credits`) | Module version and credits. | [Bot Panel](bot-panel.md) |
| `.bot features` | Lists the server's player-facing switches (the addon's Info window). | [Bot Panel](bot-panel.md) |
| `.bot offers on\|off\|status` | Stops or restores the pool bots' quest-group offers for your Battle.net account (RAM, until the server restarts). | [Bot Panel](bot-panel.md) |
| `.bot language auto\|en\|status` | Switches module bot whispers for your Battle.net account between your client's language (`auto`) and English (`en`) until restart. | `forever/docs/TB-COMMANDS.md` |
| `.bot raidchat off\|on\|status` | Stops or restores the bots' party and raid mechanic calls (bomb, charm, crowd control, boss, wipe) for your Battle.net account, until restart. | [Bot Panel](bot-panel.md) |
| `.bot who [all]` (also `list`) | Lists the bots you may order, one line each, with `basic` for bots without the engine. A GameMaster may add `all`. `.bot roster` gives the same chat list until your character sends TBM during this server run. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot add <name>` | Logs in one of your own characters as a bot; it joins your party. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot logout <bot>` (also `remove`) | Logs your bot out; on a hired companion it dismisses the hire and deletes its character. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot alts` | What your alts did while they played on their own (`AiPlayerbot.AltBots`). | [Roster and Hiring](roster-and-hiring.md) |
| `.bot hire <class> [race] [male/female] [tank/healer/dps\|spec] [tier] [level=<n>]` | Hires a companion by chat with `AiPlayerbot.HireAnywhere = 1`. By default you hire through the recruiter’s menu. The hire keeps its set tier when it upgrades gear automatically. | [Roster and Hiring](roster-and-hiring.md#hiring-a-companion) |
| `.bot summon <bot>` | Brings your own bot, or the companion you hired, to your side (no party needed), with a per-bot wait, and not in a battleground; a far released ghost with no enemy near you is raised and brought by `.bot revive`'s rules. With no name, it replies `refused usage: .bot summon <bot>` and adds `Your bots that are not with you: …` for up to eight of your online bots and hires on another map copy or more than 40 yards away, with a count of any remaining bots, or `All your bots are with you.` if they are all nearby. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot invite <bot>` | Invites your own bot, a companion you hired, or a guild bot you control into your party. A GameMaster can invite any bot. A sixth member makes a raid when raids are on. | [Roster and Hiring](roster-and-hiring.md#guild-bots) |
| `.bot uninvite <bot>` | Removes a bot from your party. Your companion alt still leaves when you log out. | [Uninvite](roster-and-hiring.md#uninvite) |
| `.bot revive <bot\|all> [here]` | Raises a dead bot of yours, or up to 40 eligible dead bots, with full health and mana. With `here`, an active summon wait blocks the raise. | [Revive](roster-and-hiring.md#revive) |
| `.bot goto <bot>` | Takes you to one of your own bots (available only when the server turns the switch on, with its wait and fee). | [Roster and Hiring](roster-and-hiring.md#go-to) |
| `.bot dungeon list\|<dungeon>` | Lists destinations or takes you and eligible party bots to a dungeon's meeting stone or entrance. Players can list destinations by default. Set `TortoiseBots.Player.DungeonTeleport = 1` to allow eligible groups to travel. | [Roster and Hiring](roster-and-hiring.md#dungeon) |
| `.bot tactics [boss] [setting]` / `.bot tactics reset all` | Shows or sets your plan for a boss: `.bot tactics` lists the bosses you changed in your instance, `.bot tactics <boss>` shows one (the boss is part of its name, its entry or `target`), and a setting word changes it: `adds-first`, `boss-first`, `default-order`, `no-aoe`, `default-aoe`, `no-fear`, `default-fear`, `no-cc`, `default-cc`, `tank-here`, `default-spot`, `reset`. The own kill order is set in the addon only. Off by default. Set `TortoiseBots.Player.BossPlans = 1` to enable it. | [Boss Tactics](../boss-tactics.md#boss-plans) |
| `.bot follow <bot> [member]` | The bot follows you, the named member or your target. | [Party Actions](party-actions.md) |
| `.bot stay <bot>` | The bot stands where it is. | [Party Actions](party-actions.md) |
| `.bot attack <bot>` | The bot attacks your selected target. During a paused dungeon run, you can order an attack on your side of a shut door. Dungeon [charm protection](../dungeons-and-raids.md#crowd-control) can block the order. Bots refuse the Deathwalker's Spirit in [Sunken Temple](../dungeons/sunken-temple.md#the-tricky-parts). | [Party Actions](party-actions.md) |
| `.bot flee <bot>` | The bot runs from the fight. | [Party Actions](party-actions.md) |
| `.bot action <intent>` | TB's party orders in chat include `attack`, `pull [seconds] [ranged\|body]`, `pullback`, `stance`, `engage`, `repair`, `sell`, `rest`, `use [bot]`, `trade`, and `raid [status\|tankface\|douse]`. `pull` can open with the tank's ranged weapon, and `body` orders a walk into melee. Answers in the `TBM:ACTION_ACK`/`ACTION_ERR` line. | [Party Actions](party-actions.md) |
| `.bot raid status\|tankface\|douse` | The raid tactics: what raid work each scoped bot runs, one step that turns a held boss's front away from the raid, or one rune doused with the quintessence in the bot's bags. | [Party Actions](party-actions.md) |
| `.bot guard <bot>` / `.bot free <bot>` | The bot holds the spot it stands on, or moves on its own again. | [Party Actions](party-actions.md) |
| `.bot interrupt <bot>` | That bot interrupts your selected caster. | [Party Actions](party-actions.md) |
| `.bot place <shape> [tight\|normal\|wide\|<yd>] [here\|target\|cursor\|tank\|at:<x>,<y>[,<z>]] [face:<deg>] [who...]` / `.bot place follow` | Puts your commanded bots in a shape and keeps them there after every fight; `cursor` waits for your minimap ping. `guard`, `stay` or `free` on a placed bot replaces its place. | `forever/docs/TB-COMMANDS.md` section 20 |
| `.bot rally [here\|clear\|at:<x>,<y>[,<z>]]` / `.bot fallback [rally\|last\|here\|at:<x>,<y>[,<z>]]` | `rally` shows, sets or clears the rally point. `fallback` orders the bots to disengage and form up at the chosen point. | `forever/docs/TB-COMMANDS.md` section 20 |
| `.bot resume` | Ends a fall back or a placement: the bots follow again. | `forever/docs/TB-COMMANDS.md` section 20 |
| `.bot pullback` | The party tank opens from range and returns to you. | [Party Actions](party-actions.md) |
| `.bot repair` / `.bot sell` / `.bot rest` (also `drink`, `eat`) | The scoped bots repair or sell junk at a repairer or vendor in reach, including a summoned field repair bot, or sit and recover. An ordered rest takes priority over automatic party buffs. | [Party Actions](party-actions.md) |
| `.bot formation [botName] <default\|melee\|queue\|chaos\|circle\|line\|shield\|arrow\|near\|far>` | Sets the party formation, or that one bot's. | [Party Actions](party-actions.md) |
| `.bot strategy <+/-/~>name[,name...] [@tank\|@heal\|@dps\|@melee\|@ranged\|botName]` / `.bot strategy reset` | Changes the scoped bots' strategies. Party leaders' edits to another player's bot last for that group. Saving or resetting requires the owner, hirer, guild controller or a GameMaster. | [Party Actions](party-actions.md) |
| `.bot use [bot]` | The nearest usable object to you (a door, lever, chest, quest object) is used by the best scoped bot, which walks to it. | [Party Actions](party-actions.md) |
| `.bot trade [bot] [money]` | Opens a trade with that bot, or with your selected bot. Enter money as a copper count or with descending units, such as `2g5s3c`. | [Party Actions](party-actions.md) |
| `.bot downtime [bot]` | Sends the scoped owned alt on its town errand: class trainer, grey junk at a vendor, gear repair, then back to you. Off by default (`TortoiseBots.World.Downtime`). | [Party Actions](party-actions.md) |
| `.bot stats [<bot>]` | One line about your fleet, or about one bot. | [Bot Panel](bot-panel.md) |
| `.bot status <bot>` | Its lifecycle stage, whether an AI is attached, the movement word, its focus mark and its master. | [Bot Panel](bot-panel.md#bot-status) |
| `.bot lease [status]` | The activity lease each online bot holds (Idle, Dungeon or PlayerMaster), counted for the world and listed for the bots you may see. | [Bot Panel](bot-panel.md#bot-lease) |
| `.bot command <bot> <words>` | Routes a whisper order to the named bot. For `sendmail <recipient> <item link or money>`, the whisper rules apply and the reply reports whether the mail was sent, submitted for processing, or refused. | [Whisper Commands](whispers.md#the-bot-command-proxy) |
| `.bot cc <mark> [bot]` / `.bot cc clear [bot]` | Puts a crowd-control mark on your target, through the named bot, your selected bot or the best-suited party bot; `clear` removes it. | [Party Actions](party-actions.md#direct-bot-verbs) |
| `.bot ready <bot>` | That one bot runs its readiness check and answers it. | [Party Actions](party-actions.md#direct-bot-verbs) |
| `.bot campfire [bot ...]` | With no fire within 15 yd, the party bot with the highest Cooking lights one next to you; then each bot within 30 yd (all, or the named ones) adds one camp feature the camp lacks. Sit by the fire and the party sits and rests with you. Needs bot camps on. | [Party Actions](party-actions.md#campfire) |
| `.bot loot [on\|off]` | The corpse-looting toggle over the scope; a bare word flips it. | [Party Actions](party-actions.md#direct-bot-verbs) |
| `.bot focus <bot\|party> <mark\|clear\|status>` | The raid mark that bot attacks first (`clear` restores Skull), or the mark it holds now. | [Party Actions](party-actions.md#direct-bot-verbs) |
| `.bot release [bot]` / `.bot corpse run [bot]` (also `.bot corpserun [bot]`) / `.bot learn [bot]` | Releases a dead bot's spirit, sends it back to its corpse, or trains it at a nearby trainer; no name keeps the current scope. | [Party Actions](party-actions.md#direct-bot-verbs) |
| `.bot armory [<bot>]` | The gear readiness of the bots you may order (claimed guild bots, your own alts in the guild, party bots), online or offline: spec and role, hit and defense against an opponent three levels up, the stats sheet and, for an online bot, the equipped slots with their missing enchants. | [Bot Panel](bot-panel.md) |
| `.bot ah <status\|reload\|empty\|update>` (also `.bot ahbot`) | GameMasters can check auction bot status, reload settings and the item pool, remove seller listings, or run a cycle. If earlier writes prevent removal, a busy seller asks you to try again in a minute. An off or stopped seller says `AH bot did not remove anything: <reason>.` | [Admin commands](../../server/admin-commands.md#the-auction-house-seller) |
| `.bot maintenance <bot>` | Restocks the bot's reagents, potions, food and water, class consumable, bandages, ammo and thrown weapon, then repairs and saves it, when upkeep is enabled. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot role <self\|bot> <tank\|healer\|dps\|clear\|spec>` | Sets the combat role or a class spec; the combat kit, gear scoring and autogear follow at once. A spec word is refused while a dungeon run, a group fill or the dungeon finder holds the bot's role. | [Roster and Hiring](roster-and-hiring.md#roles-and-specs) |
| `.bot talents <bot> [reset]` | Spends the bot's free talent points along its build, or with `reset` wipes the build and re-spends it (a respec). | [Roster and Hiring](roster-and-hiring.md#roles-and-specs) |
| `.bot autogear <bot> [quality\|ilvl]` | Gears your own bot in level-appropriate items and says when its gear is already right. | [Roster and Hiring](roster-and-hiring.md) |
| `.bot regear <bot\|all>` | Re-rolls a companion's gear within the same strength (with `AiPlayerbot.VariedCompanionGear`). | [Roster and Hiring](roster-and-hiring.md) |
| `.bot behavior <bot\|party\|raid> <toggle> <on\|off>` (also `behaviour`) | Turns a persistent behaviour on or off (loot, AoE, auto CC, mana saving, potions, and more). | [Bot Panel](bot-panel.md) |
| `.bot totem <bot\|party\|raid> ...` | Pins a shaman's totems per element, sets them as a set, or shows them. | [Bot Panel](bot-panel.md) |
| `.bot blessing <bot\|party\|raid> ...` | Orders a paladin's blessing per class, or for one player. | [Bot Panel](bot-panel.md) |
| `.bot choice <bot\|party\|raid> ...` | Orders a paladin aura, hunter aspect, warlock curse, rogue poison or pet. | [Bot Panel](bot-panel.md) |
| `.bot service <bot\|party> [portal <spellId>\|conjure <food\|water\|healthstone>]` | Lists what the bot can conjure or portal, or casts one: `portal` casts a learned mage portal (the rune is granted), `conjure` casts the best rank of the line and the items land in the bot's bags. | [Bot Panel](bot-panel.md) |
| `.bot lfg join <dungeon id> <tank\|healer\|dps>` / `.bot lfg status` / `.bot lfg leave` | The manual Group Finder fill for your own character: starts the fill for that dungeon, shows the open slots and the bots it added, and releases them. Posting a Group Finder listing fills it the same way after the timer. With `AiPlayerbot.BotLfgGroups = 1`, bot crews also advertise in LookingForGroup and invite you when you whisper the leader `inv`. | [Queues](../../world/queues.md) |
| `.bot commander bind party [<LeadBot>]` / `.bot commander bind <LeadBot> [<Bot> ...] [inparty]` / `.bot commander unbind` / `.bot commander status` | Commands your own bots from outside their party (or from inside it with `inparty`, or every bot of your party with `party`, led by the one that can tank or the one you name); a companion you hired can be bound from inside it with `inparty` only. It releases them, or lists the group you command. Owner-only, no group change, gated by `AiPlayerbot.RemoteCommander`/`AiPlayerbot.DungeonSelfClear`. | [Commander Commands](commander.md#player-commander-bot) |
| `.bot cmd <order> [arguments]` | Orders the group you command: the GameMaster `.tb cmd` order set (`move`, `attack`, `stay`, `follow`, `place`, `rally`, `fallback`, `state`, ...), with every member checked as yours when the order is given. A running dungeon run refuses the order; pause it first. | [Commander Commands](commander.md#orders-bot-cmd) |
| `.bot run start [<plan>] ...` / `.bot run stop\|pause\|resume\|skip\|status\|events\|list\|mode\|here` | Starts, controls or reads a dungeon run over the group you command (a start with no binding binds your party first, the lead being `tank <Bot>` or the one bot that can tank): the binding's lead bot leads a bot-led plan, or `lead=player` makes you lead and the tank pull. `until boss\|step N\|leg L` stops before a step; `skip` leaves the current step out and goes on. A running run refuses `.bot cmd` orders; pause it first (or set `AiPlayerbot.DungeonRunBotKeysForPlayers = 1` to have an order obeyed and the run pause itself). | [Commander Commands](commander.md#player-runs-bot-run) |

With both player-tank guide settings on, a raid leader in a raid instance can use `.bot run start [<plan>] tank <your name>`.

After a wipe in a dungeon you lead, use `.bot summon` if a bot reports that it could not return through the entrance.
Bots revived at the entrance walk back in short legs, using paths that reach only partway when needed.
They wait if the next leg would wake an enemy and check it again within ten seconds.
In Uldaman, `release` and `corpse run` skip the back entrance if the Echomok Door is shut or missing.
The `.bot release` order can release a bot during its optional automatic release pause in a battleground.
Your attack orders and target marks take priority over [the optional chase limit](../dungeons-and-raids.md#pulling).
Direct orders also take priority over the opening hold near idle enemies in five-player dungeons you lead. Bots can approach an enemy attacking a living party member below 60% health.
An attack order for a different enemy ends the tank's opening target priority.
An attack order ends fishing and puts the bot's weapons back before it engages.
In five-player dungeons you lead, bots retry their target choice sooner after losing an enemy, even on their own approach.
They honor your movement orders.
Kick, Pummel and Shield Bash can [pass the threat limit](../dungeons-and-raids.md#interrupts-and-dispels).

A refused `.bot` line answers `TortoiseBots: <verb>: refused <code>: <text>`.
Bots carry out a waiting order only while its original sender is connected.

The `.bot dungeon` summary reports summons started by the order. Bots can also follow on their own.
If another dungeon trip orders the same bot, the newer order takes priority even after that trip finishes.
The dungeon teleport cooldown still applies if you log out and back in.

After waiting out the door, bots stay free to pass while within 10 yards of its collision box.

### Ownership and tiers

- **Your bots** are the characters on your Battle.net account; a GameMaster may name any bot. Ownership is read fresh on every command, so a moved game account stops being yours at once.
- **Tactical verbs** (`follow`, `stay`, `attack`, `flee`, `action`, `guard`, `free`, `interrupt`, `pullback`, `repair`,
  `rest`/`drink`/`eat`, `formation`, `strategy`, `use`, `who`, `roster`/`list`, `stats`, `status`, `command`, `cc`,
  `ready`, `loot`, `focus`, `release`, `corpse run`/`corpserun`, `learn`) also accept the bot's master, the player whose
  binding commands it, and the leader of a group the bot is in. Other commands such as `add`, `summon`, `revive`, `goto`,
  `maintenance`, `autogear`, `role`, `talents` and `trade` need the owner, an eligible guild bot controller, or a GM.
  `logout`/`remove`, `summon`, `revive`, `role`, `talents` and `trade` also accept the recorded hirer. A hire's recorded
  master may also use `goto` on that hire. `role` and `talents` do not accept a master or group leader on that basis alone.
- Only the owner or hirer can order a bot to sell.
- **Place verbs** (`place`, `rally`, `fallback`, `resume`) address the bots you command (your `.tb master` binding or a `.bot commander bind` binding), with the same check as the whisper and party-chat form: a player who commands no bots, even a member of the same group, is refused `not-bound`. During a dungeon run they still move the bots and the run pauses itself (`outside-order`), as in chat.
- **The usual orders to a bot in a running dungeon run are refused, including orders from a GameMaster.** Pause or stop the run instead, or set `AiPlayerbot.DungeonRunBotKeysForPlayers = 1` (default `0`, the player bot-key switch, which also makes the bots carry the plan's door keys): then player orders such as `.tb order`, `.tb role` and `.bot strategy` can reach eligible bots. A tactical order causes a bot-led run to pause with the outside-order note.

Who follows whom, whose orders each kind of bot takes, what happens when the party leader changes and when its player leaves and comes back is one table on [Getting Started](../getting-started.md#who-follows-whom).

A masterless own bot in a party follows a character on its owner's account. If none is in the party, it waits in place for an order and tells the party in a dungeon.
Battlegrounds, bot-led dungeon runs, commander bindings and bots that lead their own parties use their usual movement rules.
A hire whose hirer leaves the party is dismissed; one whose hirer only logs out waits where it stands for the grace period.
An owned bot takes its returning owner as master even with its AI stopped and resumes following when it can reach the owner.
An ordinary bot that gains party leadership passes it to its owner if present, or to the first real player in the party.
An ordinary change of party leader leaves a present master in control. A free bot with no master follows the new leader.
Eligible party members can give tactical orders by whisper or party chat. In a raid, party chat reaches the sender's
subgroup. A named `follow` order selects a movement target while keeping the master assignment.
The [autonomous alt invite rules](roster-and-hiring.md#alts-playing-on-their-own) and dungeon run leadership still apply.

- A bot-led run can pull its next pack while a water creature it left behind still keeps the party in combat.
- The tank steps closer for a second attempt when a nearby pull starts no fight.
- In bot-led five-player runs, a follow goal over three yards below a lead on foot moves to the lead's feet for that order.
- In a five-player dungeon you lead, a step onto the walking map needs a complete path from the landing to you.
- Followers can cross gaps in the walking map over solid ground. Landings on the map need a route to the leader.
- Out of combat in a dungeon you lead, a stalled follower on isolated ground can step or hop down up to eight yards
  to safe floor with a route to you.
- In a five-player dungeon you lead between fights, a refused formation spot leaves followers within 10 yards on your floor and in sight where they stand while you pause.
- On your floor, followers that start within ten yards aim within five yards while you stand. Followers farther out take legs that bring them closer, with idle enemy checks along the way.
- A step to make room follows the same destination limits and moves at most two yards while you stand.
- An ordinary drop needs a path to the landing. A stalled follower recovering from isolated ground checks for a safe drop and a path onward to you that avoids entering lava.
- A formation walk with no route spends one of three attempts and checks for a way back from where the follower stands.
- Between fights in five-player dungeons you lead, followers check that raised formation places lead back to your track.
  If the check fails, they try a spot behind you and resume following if that spot also fails.
- A follower on isolated floor within a yard and a half of its formation spot can start recovery while its player leader waits.
- A route back from a perch only counts if the walking map has floor at the follower's height.
- Followers wait until a recovery step or hop finishes before checking their footing and formation spot again. A change of floor also clears earlier spot refusals.
- A follow destination on a different floor needs a route back to the dungeon leader, including destinations beyond six yards.
- The formation spot and the actual landing are checked separately. A pending landing check waits before starting the walk.
- After two seconds without progress in a five-player run with only bots, a follower can join the lead's recent steps
  within six yards and 2.5 yards of height difference, even where the height check finds no floor.
  Bot-led parties with a player use four yards.
- Near that trail, a stalled follower or one standing without floor support stays on foot and dismounts before following.
- With only bots, the trail keeps the lead's stopping point and can continue through a short drop or a missed update.
- A stalled follower checks for a wall before joining the lead's track. A clear higher sight line allows the step on a slope.
- The follower walks to the first confirmed floor at least eight yards along the route or to within 1.5 yards of the lead.
  In a party of bots alone, a point where the lead stood for one second can also end the walk.
  Shut doors, exits, magma and damaging clouds still block the walk.
- Automatic meals can wait up to eight seconds while a follower is stopped near the lead's recent trail
  where the height check finds no floor.
- In a bot-led five-player run, if magma blocks a stalled follower's catch-up walk, it tries a checked walk to the lead.
- In a dungeon run with only bots, a follower that repeatedly reports success while standing still can try a short walk
  toward the leader up to three times. During a rest or wait, it can catch up once the leader stops.
  Holds, stealth waits and active seated meals take priority. If the first launch fails, the next attempt tests a direct
  walk to the same spot on the floor.
- At a gate that closes after a plain click, bots gather on their side, reopen it, and cross together. Run status names the gate if the [wait expires](../../server/configuration.md#shut-door-waits).
- When a timed gate cuts a bot-led party off from its fight, the run can try another bot if the first cannot walk to it.
- The [ground hazard rules](../dungeons-and-raids.md#hazards) apply to a bot's own follow, formation, loot and combat walks.
  In player-led five-player dungeons, bots check cloud height using the effect's radius and keep escape destinations
  clear of creature pulses. They prefer routes that avoid entering or re-entering pulses and can leave overlapping
  creature auras in one walk. If the creature route check blocks every direction, they try the first eligible exit again.
- In five-player dungeons, these walks avoid landing in a new cloud left by a defeated enemy, even while leaving another cloud.
- When escaping a cloud left by a defeated enemy, bots check the route past the ledge line for other damaging clouds.
- In dungeons and raids you lead, bots can take a checked drop of up to eight yards to follow, fight, heal or
  raise someone on the landing level.
- A nearby walkable surface can support walking or stopping when the floor check misses it.
- When a ground walk stops, bots you lead settle in place on the nearest floor up to one yard above their feet.
- A gap under 0.05 yards counts as standing on the floor.
- With no such floor, support within half a yard below or nearby walkable surface, they return to their last supported
  spot within three yards.
- In dungeons and raids you lead, bots retry refused attack and healing walks after two seconds or two yards of movement.
- In five-player dungeons you lead, a healer with mana can stop drinking and help a fighting member out of sight and below 80% health when its usual healing choice is absent or at 80% or higher.
- The healer follows focus assignments and selects the member with the lowest health whose route is available.
- The healer skips hidden members in damaging ground effects, checking around distant members as well.
- The healer skips or stops walking to a hidden member another healer covers, unless the member is at critical health.
- The healer stops the detour if the member leaves the group or the healer's focus list, or can no longer be healed.
- A healer below 50% health skips or stops this detour to heal itself.
- The healer stops this detour if its usual healing choice is another member below 80%, or if the member it is walking to stops fighting or reaches 80% health.
- Combat from hostile spells counts while the member is still in combat with a living enemy.
- The same 80-yard limit applies to checked detours at any health. The healer waits if there is no safe route into sight and range.
- For an enemy over six yards above or below without a walkable route, ranged bots can fire from where they stand if they have sight, and melee bots look for a reachable enemy.
- A mage closes on a visible enemy by walking into spell range. When it backs away to make room for casting, it looks for a spot that keeps the enemy in range and in sight.
- When a wall, stairs or terrain blocks sight, a mage uses its usual movement to find a casting position.
- After stopping, a melee bot can still try your recorded crossing for an enemy on the same floor within 15 yards.
- Between fights in dungeons and raids you lead, bots on foot within 80 yards can walk your recorded route if their
  route is more than twice as long, including the walk to the first step. They join at the nearest visible step
  on solid ground within 10 yards and use ordinary follow if the trail fails a walk check.
- In five-player dungeons you lead, a follower can join your recorded walk from nearby on a bridge even when floor data is missing.
- On a complete walking route in a five-player dungeon you lead, a follower can walk down a step of up to three yards onto connected ground.
- Bots check a shorter follow route's landing for harmful clouds before switching to it.
- Bots keep up to 80 yards of your recent walk in the same trail they use for gap crossings.
- Between fights in dungeons and raids you lead, bots on foot check for detours to follow spots within 25 yards.
- If the route is over 2.5 times the straight distance and adds more than 20 yards, they try a clear straight walk, then a spot beside you on your floor.
- If neither walk is clear, bots within 15 yards that can see you wait. Other bots can take the detour if it avoids idle enemies.
- Follow and formation check the route they will walk for [shut doors](../dungeons-and-raids.md#closed-doors) in five-player
  dungeons you lead, including when a follower switches to your trail or a shorter walk.
- See [how stuck followers catch up](../dungeons-and-raids.md#following-and-catching-up) in dungeons you lead.
- Distant followers can take a safe route that first leads away from you while you stand still.
- In five-player dungeons you lead, bots following you can [end a meal and wait to start another until they are close again](party-actions.md#addon-action-buttons) between fights.
- Between fights in dungeons you lead, bots on foot catch up if over 20 yards away or over six yards up or down
  and they have not come two yards closer for three seconds.
- Bots keep their formation walk while getting closer and keep gathering within their allowed range.
- When a ground route fails, followers try your recent steps, including crossings up to 15 yards on the same level.
- Between fights in a five-player dungeon, followers check the floor to join your trail, then use your recorded heights
  to cross gaps in the walking map.
- Followers stay where a recorded trail section ends, even when the walking map has no floor there.
- Within 40 yards, a follower can take a checked shortcut up to 40 yards to avoid a long walk.
- When followers start walking the last stretch of your trail, they save your position so they can follow your next turn.
- Followers try your trail after two seconds of refusals for missing floor support, even when the map shows a route.
- A shorter crossing refused for missing floor starts the same two-second wait before followers try your trail.
- Followers join the nearest reachable part of your trail and can follow it around a corner to where you jumped.
- Followers already past where you jumped can rejoin beyond the gap if they have a clear walk within 15 yards.
- Followers check where each trail section ends and refuse sections that end over four yards below both of you.
- Followers stop if a door closes ahead during a trail walk.
- Followers use the usual idle-pack checks on trail sections up to seven yards and try another way if a section fails.
- Followers leave extra space around idle packs when pack holding is enabled.
- Stalled followers wait at least three seconds between checks for a way off isolated floor, even if a trail walk starts.
- With no complete route to you, follow and formation walks refuse landings over four yards below both of you
  while followers have your trail or you are on their level.
- Followers look for another way to reach you after refusing a step that lands too low.
- While stepping off a ledge, followers skip low landings and can try a shallower landing or a step sideways.
- In five-player dungeons you lead, they then try another bot’s recent walk.
- Followers then test a safe start two to five yards aside and can still take a short ledge step.
- They retry after two seconds or when you move a yard, and whisper once after at least ten seconds without a way.
- Followers can copy your latest drop to a checked landing with a route to you, even after you walk uphill from it.
- In five-player dungeons you lead, melee bots stop chasing across gaps unless a walking route or your recorded steps lead to the enemy.
- Followers keep their original footing check along a walk. Doors and other hazards still stop unsafe walks.
- A follower that loses footing tries a recorded step below it, then returns to the same spot at most twice in 30 seconds; after that it follows normally, keeps that spot as its anchor and walks only where the next step has floor.
- In dungeons you lead, healers can take a safe detour of up to 80 yards to get within healing range and sight or
  reach a nearby body.
- A healer on a [resurrection walk](../dungeons-and-raids.md#dead-bots) keeps going between legs. Your movement orders
  take priority.
- After a refused resurrection walk, the healer waits two seconds or until the healer or fallen member moves two yards.
- In player-led dungeons, ranged companions check for sleeping enemies before stepping off a ledge to reach a target.
- Companions skip automatic area taunts, shouts, and Thunder Clap near sleeping enemies.
- Companions check the route and landing before flanking or charging toward an enemy.
- When choosing a new target, companions stick to the party's fight or follow your attack or mark.
- Tanks and melee companions can approach visible shooters on clear paths when there is no boss they can damage.
  Tanks can also go when a shooter attacks a party healer below 35% health.
- An order ends the [wait after reclaiming outdoors](../dungeons-and-raids.md#dead-bots), so the bot can move as ordered.
- While waiting after reclaiming outdoors, bots can surface for air or finish escaping magma, then keep waiting.
- During that wait, a bot can continue its own walk out of a ground hazard when its escape attempt repeats.
- The switch `TortoiseBots.Player.Commands` (default `1`) turns most player `.bot` verbs off. Players can still use `version` (and its aliases), `features`, `offers`, `language` and `raidchat`. `TortoiseBots.Player.MaxBots` (default `4`, `0` to `39`, a higher value clamped to `39`) caps how many owned bots one account logs in.
- `.bot revive` is on (`TortoiseBots.Player.Revive = 1`) and the per-bot wait is `AiPlayerbot.OwnedBotSummonCooldown` (default 300 s). Test mode is off by default and for test servers only. `TortoiseBots.Player.ReviveTestMode = 1` lifts the alive, combat and revive wait rules for a non-GameMaster caller. `here` still checks that you are alive and that the summon wait has ended.
- By default, `.bot summon` requires you to be alive. A successful summon or a follow order ends a bot's dungeon exit wait.
- Late bots can still join you on the way from the meeting stone to the portal. If you leave the dungeon area while `.bot dungeon` is waiting, they stay put and you get one report.
- With `TortoiseBots.Player.DungeonTeleport = 1` (default `0`), a player's `.bot dungeon` needs a group of `TortoiseBots.Player.DungeonTeleportMinGroup` online members (default 5) and, with `TortoiseBots.Player.DungeonTeleportRequireRoles = 1`, at least 1 tank, 1 healer and 3 damage dealers, and a per-character `TortoiseBots.Player.DungeonTeleportCooldown` wait (default 60 s). GameMasters skip the switch, group and wait rules.

## GameMaster commands (`.tb`)

`.tb` is the module's host command table. Its rows need the GameMaster permission and some need extra permissions. Players can give tactical `.tb order` commands, including repair, to bots they master or command or whose party they lead. For unowned bots, they can also give the other order verbs, set roles and change the master. On owned bots, these actions require the owner, hirer, guild controller or a GameMaster. Party orders and role changes report refused bots by name and proceed for the others. The player subsets of `.tb lfg`, `.tb party`, `.tb pet` and `.tb los` also have their own scopes. See [Admin Commands](../../server/admin-commands.md#permissions). The GameMaster rows and groups:

| Group | Examples |
| :--- | :--- |
| Bots and groups | `.tb login <character> [master\|free]`, `.tb logout`, `.tb group` / `.tb ungroup`, `.tb layout <leader>`, `.tb free <bot> on\|off`, `.tb status`, `.tb where <bot>` |
| Pool and population | `.tb pool create\|start\|stop\|status\|population\|prune\|purge\|purse` |
| Auction house seller | `.tb ahbot status\|reload\|empty\|update` |
| Dungeon plans and runs | `.tb plan list`, `.tb plan <plan> info`, `.tb plan <plan> check <character>`, `.tb plan reload`, `.tb run start\|replan\|stop\|pause\|resume\|skip\|status\|events\|list\|mode\|here` |
| Commander bonds | `.tb commander status [<commander>]`, `.tb cmd ...`, `.tb master ...`, `.tb party ...` |
| Orders, gear and talents | `.tb order`, `.tb craftorder`, `.tb guildorder`, `.tb gear`, `.tb equip`, `.tb spec`, `.tb talents` |
| Diagnostics | `.tb perf`, `.tb state`, `.tb snapshot`, `.tb threat`, `.tb trace`, `.tb why`, `.tb los <a> <b>`, `.tb unported`, `.tb onyxia` |
| Test helpers | `.tb level`, `.tb train`, `.tb mount`, `.tb cast`, `.tb additem`, `.tb gearup`, `.tb arena`, `.tb spellcheck`, `.tb removeitem <bot> <item id> [count]`, `.tb removeitem <bot> guid <guid>`, `.tb bags <bot>`, `.tb unequip`, `.tb setskill`, `.tb knock`, `.tb speed` |

The [run trace](../../server/run-trace.md#trace-records) gives the check that refused a pull action when available.

Commands that create bot characters, including hires, are blocked during shutdown and work again if it is cancelled.

The full row-by-row list, with every argument and refusal, is `forever/docs/TB-COMMANDS.md`. `.tb plan` and `.tb run` are documented on the [Dungeon Run Leader](../dungeon-run-leader.md) page; `.tb los` (the server line-of-sight query) is on the [Line of Sight Query](los-query.md) page; `.tb snapshot` (talents, worn items, enchants and item source as data) is on the [Bot Snapshot](bot-snapshot.md) page.

`.tb run events` shows the point and walking distance when a tank takes a route around a corner for a body pull.
In bot-led five-player runs, the optional walk floor check can log or briefly hold uphill companion walks.
After a failed stand pull and walking retry against a stationary enemy, the run pauses and gives the reason.

In bot-led dungeons, followers can search for a route round a shut door, including via stairs, and retry it if interrupted.
Ordinary follow, formation and stay returns wait while that walk is active or ready to retry.
A door opening ends a blocked return wait. The follower takes a safe trail or resumes ordinary follow.
Followers remember their checked formation place and search up to three paths when choosing a new one.
If a sight check takes more than one second, the follower tries to walk to the leader's spot.
A door that shuts behind a follower leaves its remaining route in use.
They check again before the wait expires. During combat they go round for a target behind the door and give enemies on
their side priority. Hunters check up to three routes to shooting range and prefer a different direction after a shut
door blocks a route. For Freezing Trap, they stop after three blocked routes and can try every spot if no shut door
blocks a route. The door check also covers rogue walks to Sap. Bots also check for shut doors before taking a straight
rescue step, walking to the edge of their stand area, escaping after revival, or walking to raise a party member. After revival, a bot checks up to three escape routes and uses the first one clear of
shut doors; after a blocked route it prefers a direction at least 60 degrees from every blocked direction. See
[Shut-door waits](../../server/configuration.md#shut-door-waits).
Follow and melee chase keep tracking their targets when the route is clear.
[Hunters](../../classes/hunter.md#dead-zone--melee-weaving) stop walking to shooting range when they switch to melee attacks.
Between fights in a five-player dungeon you lead, follow can retry a blocked stair walk along the connected floor
or cross a short, clear connection marked on the walking map.
A run leader outside opening range can walk closer to a shut key door on a clear route, then wait for it to open.
The shorter route to the door still respects the stand boundary, ledge, side room, clouds, idle packs and dungeon exit.
In Scholomance fights you lead, a bot trapped behind a side-room gate fights visible guardians even if you are trapped with it, and resumes following you when the gate opens.
It keeps fighting if you release outside while the dungeon waits for your return. Bot-led runs use their own gate rules even if you lead the party.
At a shut key door on the walk without a rule on that leg, nearby bots can open it and cross while an absent member gets up to 60 seconds to return.
The bot that opens a shut door stops before the leaf on its own side, also when it comes from a slant, when that stand is within the object's reach; a leaf standing off the object's middle or thicker than the reach gives no stand inside or across the leaf.
The bot walking to open a gate is not held by the shut-door check of that gate only on its own side of the gate's plane; a way with a point across the plane, a follow, a running spline and other walks are checked as before, and the others wait on the near side until it reads open.
At a lever beside a shut door, a bot in a bot-led run uses the plan's standing place when the nearer one is behind the door.
In player-led five-player dungeons, the tank can respond to [emergencies during a pull](../dungeons-and-raids.md#pulling).
After the pull, a tank idle for five seconds can take a safe route toward a party attacker. Stay, follow, passive and your target marks take priority.

With shut-door checks on, bots returning to a stay place they have reached can wait until a shut door opens or
the wait time runs out. In a five-man run, a member can also use the lead bot's route around the door. Raid
returns require the raid setting too. Fresh run orders can send bots to a new point and cancel a pending detour.

Healers in bot-led dungeon and raid runs attack from their current position.
See [healer combat behavior](../../classes/overview.md#healer-off-dps-offdps).
Bots discard expired records when they check a new walk to buff a party member during a dungeon run.
When firm hazard avoidance and keeping the dodge landing are active, followers with a slot inside a hostile
cloud stop on clear ground within reach and sight of the leader if they can, or just outside the cloud.
Healers use their usual follow behavior.

Forever raid groups: with `TortoiseBots.Raid.Enable = 1` the host's party commands (`.tb login` with a master, `.tb group`, `.tb party`) and `.bot add` with a `TortoiseBots.Player.MaxBots` above 4 form raids up to 40 bots, and `.tb layout <leader>` puts a raid into subgroups with a main tank, off-tanks and tank healers. See `forever/docs/RAID-GROUPS.md`.

A bot-only party formed with `.tb party` stays together without `.tb master`: the orphaned-party sweep skips it until the group disbands or a real player joins or leaves, and a free bot leader keeps leading the party on its travels.

When a travel route calls for a boat or zeppelin, bots walk to the boarding point and ride to the dock selected by the route.
For a walk beyond 300 yards, bots need linked travel locations with a reachable walk at each end.

Automatic gear upgrades, including `.tb gear <bot> upgrade`, do not replace a worn item with a broken copy. A healthy duplicate in the bags can still replace broken gear. Explicit item equip commands remain available.
During automatic bag upgrades, a tank can take a lower-scoring shield over an off-hand weapon, and a forced item can replace unlocked gear regardless of score.
Gear checks after loot or quests count each copy's own bonuses, including hit, critical strike, attack power, spell power, healing and mana per five seconds from item stats and equip effects.
Passive upgrades keep a working piece, including gear from `.tb gearup` or `.tb equip`, until a higher-scoring piece is available. A level 60 hire with a gear tier keeps its set. Player locks still hold.

Administrators can use `.tb gearup` on player-owned bots they control. The order uses the bot's spec weights and weapon rules.

`.tb equip` wears the copy the bot already owns — the piece it wears, or the copy in its bags — and creates the item only when the bot owns none. A ring or trinket already on still takes a second copy while the other slot of its pair is empty (a unique item does not). `.tb additem` followed by `.tb equip` therefore leaves no second copy in the bags. A piece whose name is retired or a test item stays in the bags from `.tb additem`; `.tb equip` still wears it.

## Addon channel (TBM)

After your character has sent TBM during this server run, the addon can retry through chat with `.bot roster`, `.bot inv`, `.bot inventory`, `.bot item`, `.bot professions`, `.bot lootlog`, `.bot bossplan` and `.bot order`. Replies still go to the addon. [Chat fallback](addon.md#transport)

The addon talks to the server as addon messages prefixed `TBM`, and the server answers on the TBM lines listed in the [Addon](addon.md) page. The verbs the server registers are `action`, `add`, `ai`, `alts`, `armory`, `autogear`, `behavior`, `blessing`, `bossplan`, `cc`, `choice`, `command`, `corpse`, `corpserun`, `downtime`, `dungeon`, `features`, `focus`, `formation`, `free`, `hire`, `inv`, `inventory`, `invite`, `item`, `learn`, `lease`, `list`, `logout`, `loot`, `lootlog`, `maintenance`, `order`, `professions`, `ready`, `release`, `remove`, `revive`, `role`, `roster`, `run`, `service`, `stats`, `status`, `strategy`, `summon`, `talents`, `totem`, `trade`, `uninvite` and `who`. With commander commands available, they also include `commander` and `cmd`. Anything else answers `TBM:ACTION_ERR|<verb>|unsupported|not available on this server yet`.

## Whispers

An invalid quest number or quest link in `doquest` leaves the bot's current quest choice in place.

See [Questing with your bots](../quests.md) for sharing quests and accepting or handing them in together.

A bot keeps a completed quest ready to turn in if the rewards do not fit or requirements are missing.
When that happens at your chosen quest giver, the bot leaves other nearby quest givers alone.
It tells you why at most once a minute, even with bot texts off, unless you set the bot to silent.

The words a bot obeys by whisper or party chat, their tiers and their parameters are on the [Whisper Commands](whispers.md) page. On a server that turns on `TortoiseBots.World.GuildAcceptPlayers`, a guildless player can also ask a bot of a bot-run guild for an invite by whispering it `ginv`, `can i join` or `invite me`; that request is answered before the command list and has no tier. The `.bot command <BotName> <words>` proxy hands the words to that bot through the same path as a whisper, so a macro can route an order without addressing the bot ([Whisper Commands](whispers.md#the-bot-command-proxy)).

## Party-wide commands elsewhere

The party action, commander and hiring pages describe the full design. Where a page describes a command you cannot find in this index, this page is the current list for the ForeverCore build.

Servers can let ranged bots and healers hold their casting position when their target turns. See [Ranged chase settings](../../server/settings/combat.md#aiplayerbotrangedchaseownside).
Servers can also set [where a ranged chase starts](../../server/settings/combat.md#aiplayerbotchasekeepsside).

In dungeons, bots step over a checked ledge edge and then down to the checked landing.
Only a step that starts moving counts toward the limit on ledge steps.
When chasing around dangerous ground, bots follow the checked detour.
Bot-led Shadowfang Keep runs avoid ten gaps in the upper floor's walking map. <!-- #WIKI Dungeon runs -->

- Fixed walks into a gap prefer the reachable exit closest to the goal. A tank can finish returning from a pull there.
- Saved plan points keep their coordinates, including those inside gaps.
- Bots outside the gaps use their usual approach and sight checks when the spell or pull has a range of at least eight yards.
- Bots try their next action if a flee would start or end in a gap.

In a dungeon you lead, a new `.bot place` or `.bot fallback` order ends the healer's entrance wait after two return deaths.
In chat, a command, or a message that starts with one, such as `follow me now`, can end that wait.

Placement order lifetime: any newer per-bot movement order ends that bot's claim before it runs (`guard`, `stay`, `free`, `follow`; a new `stay` is kept, the row's old one is not). A successful `guard` cancels queued automatic walk-backs and replaces the hold; a failed guard keeps it. A refused slot or a failed order leaves that bot's previous hold exactly as it was: it keeps walking back to the slot it already had. A fall back holds its bots passive until they reach their slots, and that hold never delays the walk itself. `resume` waits for its own follow result; once that follow ran the row is cleared on the next tick even when another order is queued. A failed follow keeps the placement and tells the connected commander. Automatic walk-backs and row-release follows do not supersede a pending minimap ping; explicit commands still do. A slot is 3D: a bot knocked onto a ledge or balcony is walked back even while its X/Y still match. A minimap ping from another map or instance answers `other-map` and moves nothing.
