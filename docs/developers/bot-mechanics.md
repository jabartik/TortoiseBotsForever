---
id: developers-bot-mechanics
title: Deep Bot Mechanics, Quirks & Capabilities
category: developers
summary: Target selection, interrupt and crowd-control rules, movement, upkeep, and the guards that are active in the Forever engine build.
tags: [mechanics, quirks, targeting, threat, interrupts, movement, ai]
relates_to:
  - developers-strategy-engine
  - developers-architecture
---

# Deep Bot Mechanics, Quirks & Capabilities

This page describes the engine that the `TORTOISEBOTS_SLICE1` build compiles. A value, trigger or action that the slice registry does not list never runs, however complete its class looks in `ai/playerbot`; see [Strategy Engine & Action Scheduling](strategy-engine.md).

Pure rules live in policy headers grouped by domain. The value file translates game objects to plain facts; the
policy decides. That split is why a rule can be read and tested without a server.

## 1. Target selection

| Intent | Registered key(s) | Rule owner | Main rule |
| :--- | :--- | :--- | :--- |
| Tank | `tank target` | `TankTargetValue.cpp`, `TankAddPickupPolicy.h`, `MainTankPolicy.h`, `policy/combat/AttackerOfNonTankPolicy.h` | Bucketed order: loose mobs the tank holds nothing on first, then held mobs in reach, then held mobs out of reach. Loose mobs on a non-tank group member come first (the healer's before a damage dealer's, nearest within a rank). An explicit main tank with an off-tank beside it holds its mob; off-tanks peel to loose adds. |
| DPS, single target | `dps target` | `DpsTargetValue.cpp`, `policy/combat/DpsTargetPolicy.h`, `policy/combat/RunnerFinishPolicy.h` | Explicit attack-order target first; then a raid mark and runners below 30% health; then the group tank's target (which the skull yields to while the tank is on another mob: the skull picks only when the tank is on it or has none); then the lowest-health attacker outside crowd control. A damage dealer leaves a unit under breakable CC (and its current-target check and DoT rows stop on it) while another uncontrolled enemy remains; with every remaining enemy held it falls back to breaking the hold. A melee DPS bot of a dungeon group (not a raid) skips a mob when its straight walk goes deeper into an unpulled pack's aggro reach (plus 3 yd; a pack with no sight of the walk does not count) than the bot already stands (`policy/combat/PackSafeKillPolicy.h`; a mob within 6 yd and in sight, an explicit order and a raid mark are not filtered; creatures already fighting or passive are no pack; a mob on a non-tank member is never refused while no tank lives or a member is below half health; one mob is refused for at most 8 s; the verdict is kept 2 s per bot and mob and a pass reads sight at most 24 times); with nothing left it waits by the tank. |
| DPS, area | `dps aoe target` | `DpsTargetValue.h` | Highest-health enemy, so damage-over-time and cleaves run their full duration. |
| Crowd control | `cc target`, `rti cc target`, `rti cc` | `CcTargetValue.cpp`, `policy/combat/CcMarkHoldPolicy.h` has the mark-hold rule, `policy/combat/AutoCcPolicy.h` the automatic pick and creature-type fit, `policy/combat/AutoCcHoldPolicy.h` the group's reservations; `AutoCcStrategy` is the marker | One mark has one owner. The assigned mark wins over any free pick. `auto cc` is on by default for a bot owned by a real player in a party (open world and 5-man dungeons); raids, battlegrounds and a guided run keep their own rules, and a saved player toggle wins. Automatic CC takes an unmarked loose add with one other free enemy up, or with three free enemies a mob on the tank (not by a root, a trap or Repentance, and not in a raid); it skips bosses, a mob the tank or a human attacks or targets, one under a player's attack order, one below 80% health (50% once reserved), those with periodic damage, the last mob, skull/raid marks, already-controlled mobs and a mob whose holds the party broke twice; one bot holds one mob. The pick reserves the mob for its caster at once: `IsCcMark` then reads it as a CC mark, so target picks, DoTs and area spells spare it for up to 10 s until the CC lands. The why trace (`.tb why`) notes each refusal as `autocc ... why=<reason>`. Polymorph fits beast/humanoid/critter, Hibernate beast/dragonkin, Shackle Undead undead, Banish demon/elemental, Entangling Roots and Freezing Trap any creature, Repentance any creature; a healer takes the add only when no non-healer party bot has a fitting CC that is cast automatically for that creature. Seduction (the succubus) humanoids. Fear, Scare Beast and Turn Undead stay on assigned marks, and Sap needs out of combat. |
| Grind destination | `travel target`, `grind target` | `GrindSpotPolicy.h`, `GrindTargetValue.cpp` | A destination is level-appropriate: below level 10 the creature window is `[bot-2, bot+1]`, from 10 it is `[bot-2, bot+2]`. A spot is skipped once as many bots hold it as it has room for. |
| Grind mob | `grind target` | `GrindTargetValue.cpp`, `PullRegenPolicy.h` | `attack anything` picks the mob (solo grind only). A masterless bot below 10 takes mobs at most 1 level above it; from 10 the ceiling is +4. A wounded masterless pool bot starts no new pull below `AiPlayerbot.MediumHealth` (70) or `AiPlayerbot.MediumMana` (40). |
| Attack arming | `attack` | `AttackAction.cpp` | `Player::Attack(target, meleeAttack)` arms melee. A bot designated ranged with no usable ranged weapon is armed for melee so it swings once the mob closes. |
| Dispel / decurse | `party member to dispel` | `PartyMemberToDispel.cpp`, `policy/heal/DispelTargetPolicy.h` | Spreaders first, then players/bots, then combat pets; explicit boss priorities stay above spreading. Each bot claims a pick per dispel type for a few seconds so several decursers clear different targets. |
| Enemy player | `enemy player target`, `enemy player targets`, `enemy player near` | `EnemyPlayerValue.cpp`, `WorldPvpSeekChecks.cpp` | Duel opponent and players attacking the bot come first, then proximity. Open-world seeking needs a PvP-flagged target and stands down near a graveyard (80 yd, either faction). |
| Enemy healer | `enemy healer target` | `EnemyHealerTargetValue.cpp` | Surfaces an enemy casting an interruptible heal as the interrupt/focus target. |

**Helping a party member in a fight.** A grouped bot fights what attacks a living member of its group within `AiPlayerbot.SightDistance` (default 60 yd), not only what attacks itself: `AttackersValue::AddTargetsOf(Group*)` adds each member's attackers, current and last target, and pet's attackers, and `IsValid` keeps one only while it fights that member. A bot in `follow`, `stay` or `guard` does not refuse such a target for its distance from its leader.

## 2. Interrupts and crowd control

An interrupt order first checks that the target is casting and picks one bot with a ready interrupt (`TbTactics`); the queued order then runs through that bot's class context, which supplies the spell action. The class contexts are compiled, so the class-keyed actions are real:

| Class | Interrupt action key(s) |
| :--- | :--- |
| Rogue | `kick` |
| Warrior | `pummel`, `shield bash`, `intercept` |
| Shaman | `earth shock interrupt` |
| Mage | `counterspell` |
| Priest | `silence` (shadow) |
| Warlock | spell lock (Felhunter) actions in the warlock context |
| Paladin | `hammer of justice interrupt` |
| Druid | `bash` |

The class actions re-check range and castability on their own turn; a refusal ends the order rather than inventing a fake cast.

**Pets stay off controlled targets.** `PossibleAttackTargetsValue::HasBreakableCC` and `HasUnBreakableCC` strip
controlled targets from the pet's candidate list. Breakable covers polymorph, frozen targets, Sap, Gouge,
Shackle Undead, Hibernate, Freezing Trap, Seduction, Repentance and Wyvern Sting. Unbreakable covers stuns, fears
and roots. The skull mark remains an explicit override, and Viscidus stays attackable during the shatter phase.

Checks on channeled area spells discard records for stopped channels and expire records that are no longer used.

## 3. Movement

| Subsystem | Behaviour |
| :--- | :--- |
| Formations | `default`/`near`, `melee`, `queue`, `chaos`, `circle`, `line`, `shield`, `arrow`, `far`, `custom`. Offsets are relative to the master's orientation. Each bot walks to its own slot (`FormationStationPolicy.h`) and keeps it while the leader moves: the walk re-aims at the moving slot on a throttle, settles inside 1 yd, and re-arms past 1.5 yd or on the leader's stop, so the shape survives a walk instead of the follow generator's dead zone parking everyone several yards out. A leader turning in place does not move the slot until the turn passes ~45 degrees and the slot actually leaves the exit band; "update follow" shares one 5 yd dead zone (`FollowDeadZonePolicy.h`) and measures it to the formation slot when one is known. `queue` is a single-file column: each follower stands at follow range behind the member ahead, on that member's facing. |
| Catch-up mount | With `AiPlayerbot.BoostFollow` on, a bot far behind mounts to catch up without cancelling an in-progress mount cast on follow; it stays mounted while following a mounted leader, defers routine out-of-combat buffs while riding with a moving mounted leader, and dismounts only for combat, a dismounted leader, or indoors/restricted areas (`MountFollowPolicy.h`). |
| Flee and kite | The `flee` strategy reacts to panic, being outnumbered, and critical health with no master; `kite` is registered too. A bot answering a real player keeps following the player's orders instead of running away on its own. A dungeon run's tank takes no critical-health flee (`IsRunTankInInstance`: the run's own tank read, `IsTankMember`, on the plan's map and in the copy of it the run started in, so a stored tank role on a class that cannot tank is no tank there) and keeps its defensive cooldowns; outside that instance it flees like any bot. In a dungeon a flee along the party's trail (a caster's back-off, or the general flee) never goes to a point more than 30 yd from the group's tank; outside dungeons there is no such leash. |
| Dungeon follow stall | A bot behind the leader inside a dungeon that has not moved a yard for 2 s (beyond follow range + 3 yd and never inside the shared 5 yd follow dead zone, while not eating, casting or rooted) latches a rescue: ledge step-down first, else a module `MoveTo` along the navmesh path, at most once per 2 s, backing off to 8 s, and giving up for a minute after five walks that could not start. Past sight range the same rescue arms at once. `DungeonFollowStallPolicy.h`, `FollowActions.cpp`. |
| Transports | Bots board or leave at the master's position. See transport following below. |
| Party facing | Tanks anchor face-away moves on their nearby held enemies, preserve the preferred flank, and allow four seconds for a move to settle. A candidate must keep the party outside every held enemy's front and the held enemies in the tank's forward half-plane when facing any of them; otherwise this action holds. Every class rotation's generic `ClassStrategy` carries `not facing target` -> `set facing`: a stationary bot auto-attacking in melee (its armed swing's victim is the current target, alive and in melee reach), not casting or channeling and with no facing turn already running, outside the front arc turns in place with a forced instant orientation (`MeleeFacingPolicy.h`, at most one turn per 500 ms, relevance below normal cast rows). That covers melee kits, a hunter in its `close` mode and a caster swinging out of mana; `tank face away` turns the tank toward its target when the sidestep launches. Melee DPS retain `rear flank`. |

Transport following handles boats, zeppelins, the Deeprun Tram and city lifts. When the master is on another
platform, a bot on foot within 20 yd horizontally and 12 yd vertically is put beside the master's deck position
using the platform's own coordinates and becomes a passenger. Boats and zeppelins must be stopped. A bot on a pier or
tower can also board within 10 yd of a deck point at about the same height.
At a known pier, a distant follower first tries a dry path of up to 60 yd to the pier. Getting closer refreshes its tries, and it retries a refused walk after three seconds.
At other stops it can try the player's last dry spot first, then look for a closer approach, up to four attempts per stop.
The bot can follow the dry, supported part of a partial path. If it misses the boat, it can catch up after the player gets off.
For a stopped tram or lift, distant bots still follow toward the station edge.

A passenger waits for its own platform to stop. On a boat or zeppelin, the bot teleports to a player on foot on dry,
supported ground on the same map within 100 yd. Static ground or the dry navmesh must support the landing. The player can keep moving.
If the player jumps off a moving ship, followers can catch up from aboard once the player reaches dry ground.
If no complete dry walk starts within five seconds after leaving or the ship departs, the host can place the bot at the player's dry position.
On a lift or tram, the bot teleports to the master on the same map once the master has left the platform, moved less
than one yard for at least one second, is neither falling nor teleporting, and is within 30 yd horizontally and 15 yd
vertically. If the bot cannot leave, it stays aboard and checks again. The host's ordinary catch-up handles a master
who walked away. The boat and zeppelin boarding fallback samples the model because a land path can lead into water.
Vehicle seats stay under core control. Stale transport state is cleared. Each changed follow decision is logged as
`[W5] follow-ride`. See `runtime/policy/movement/TransportFollowPolicy.h` and `MovementActions.cpp`.

With `AiPlayerbot.MovementReasonLog = 1` (default `0`), an out-of-combat grouped bot writes at most one point-move line
per second. It gives the action name (`formation station`, `follow`, `loot`, ...), target point and map, and distance
from the bot. The line goes to the server log.

Transports use ForeverCore's own passenger model. Surfaced travel works: the travel graph chooses a walk, a flight
path, a boat or zeppelin, the Deeprun Tram or a lift, and the host seams fly and ride it (`host/TbHostTaxi.cpp`,
`host/TbHostTransport.cpp`, wired through `host/TbTravelNodeHelpers.h`; lifts in `MoveToTravelTargetAction`; every
bot rides a lift on its travel legs and on any move to a point on the other level of a lift place (rpg, grind, loot:
`MovementAction::MoveTo` -> `MoveToTravelTargetAction::RideLiftToward`), and a follower whose leader stands on the
other level of a lift place (the Undercity floor under the Ruins, a mesa top) rides to him instead of following down
the shaft (`MovementAction::Follow` -> `MoveToTravelTargetAction::FollowViaLift`; a leader aboard is boarded with by
the transport follow); while a bot rides a lift car the `riding lift` value keeps `move to travel target` queued
(travel and follow strategies) and the `lift ride` multiplier vetoes every other action, so eating, drinking or a
buff never leaves the bot at the level it boarded, and a ride whose bot walked more than 4 yd off the car ends as
`aborted` instead of placing it at the far level: `MesaLiftPolicy.h` `LiftRideVetoesAction` / `LiftRideDrifted`; a
walked travel leg stops at the edge of a sheer segment, more than 5 yd up or down and twice as steep as long (or 10
yd on a live navmesh path so short spiral stairs pass), and backs off repeated shaft refusals (`RouteReplayPolicy.h`
`FirstShaftIndex`, `ShaftRefusal`), while local floor-level probes stay within a step of the mover's level
(`FloorLevelPolicy.h`) so a stored leg along a lift shaft or a missed upper floor no longer slides a bot down the
Undercity lift hub or under dungeon floors). The follow step boards and leaves through
`MovementAction::FollowOnTransport`, as described above. An order `ride` ends at the first dock the transport stops
at after it has left the bot's boarding dock; the ride tick runs from the bot pass (`TbBotMgr`), not the engine, so
a crossing that drops the brain still ends, and a ride still aboard one transport cycle after that dock gets off at
the next stop and fails as `ride-timeout` instead of staying aboard. The legacy taxi-follow helpers remain unported
(`forever/docs/UNPORTED.md`), so the engine's direct fly calls answer "did not happen" and a bot does not follow its
player's taxi. Jumping is ported: `JumpAction` drives the core's jump spline, and bots hop on their own while
following (`AiPlayerbot.JumpFollow`), closing on a target (`AiPlayerbot.JumpChase`) and idling
(`AiPlayerbot.JumpNoCombatChance`); automatic hops never run in dungeons or raids (`JumpPolicy.h`). The search for a
jump shortcut is limited (`JumpSearchPolicy.h`): all bots together get about 50 ms of path searches per server turn
(a player's own `jump` order has a second such pot), a search cut by that limit gives up, a try searches from the
bot's own spot at most 6 times (the direction to the target first) so that other take-offs are reached, a bot whose
automatic try failed waits 10 s (less when its target has moved more than 10 yd), and a spot that no jump can use
costs no search; the bot meanwhile follows the ordinary way. Dungeon runs' own hops do not use this search. Falling
stays unported.

## 4. Sustenance and gear

| Mechanic | What the Forever build does |
| :--- | :--- |
| Food and water | `host/TbAutoFood` seeds pool bots, free bots, hired companions and owned companions with a live real-player master with level-fitting vendor food, and water for mana users, on login and level-up, tops their stacks up every minute while they play, and stocks dungeon-run party members while their run is live and the run rests them (only the food or water the member is short of, water first for a mana user and its food only once it carries water, so the last free bag slot never goes to food while water is missing, and the old tiers are kept until the new stack is stored). The engine's `food` and `drink` strategies then eat and drink out of combat, but only when a usable bag item exists or the item cheat applies; a rest order sets the `rest to full` value. While the master moves, a meal starts within `EatDrinkMaxDistance` of the master; farther away the bot follows first. The rations carry the mark of a dungeon run's lent item (`RunGivenItems::Kind::Ration`): held in memory only, never saved or merged, not sold, traded, mailed, auctioned or banked, and never counted for a craft or a quest (with enough of its own, the free stacks are thrown out first); a bag change throws them out instead of moving them, and a player's companion or a hire keeps the lower-tier food that is its own. |
| Companion field kit | `host/TbFieldKit` is the one bounded top-up for a hire, a pool or free bot and `.bot maintenance`: class reagents, a healing potion, a mana potion and a dark rune for mana users, First Aid bandages, one thrown weapon for rogues and warriors, the vendor rations, and the named combat items at the gate each row asks for (Thistle Tea for a level-60 rogue, a Goblin Sapper Charge for a non-healer with Engineering 205, a Greater Stoneshield Potion for a tank spec from level 46, a Free Action Potion from level 20). The hire provisioner seeds it, the hire lifecycle re-runs it hourly, `BotMgr::Think` tops a pool or free bot up hourly, and each step is idempotent. `.bot maintenance` also runs TB's consumables step (`StockConsumables`): weapon oils by class and spec, sharpening stones and weightstones, and the four rogue poison lines; a hire's kit does not. |
| Group combat | A bot does not sit down while group members within sight are fighting; eating and drinking bots stand when combat starts. |
| Raid consumables | With `TortoiseBots.RaidConsumables` at 1 (items) or 2 (free), the non-combat `raid consumables` strategy runs `raid consumable` when the host's due list says a category is missing (raid map, dungeons with `.Dungeons`, a group with a real player, alive, out of combat, never mid-cast; one try per 3 s per bot). Mode 1 uses the item the bags hold (`BagUseFor`) on the bot itself or, for a weapon stone or oil, on the equipped main-hand weapon (never a cast at nothing); mode 2 casts the table's checked row (`ApplyFree`). A use the game refuses waits 30 seconds on one named cooldown instead of repeating every 3 s; a player's own bot gets free mode only with `.FreeForOwned`. Off at 0, the shipped default. |
| Conjured sharing | A mage bot fills an empty trade window with the best conjured food its spellbook allows for the player's level, plus water for a mana user; a warlock bot moves a Healthstone it carries into the window (or casts the rank the player can use when it holds none and has a shard) and casts the Soulstone buff on a player who has none (the item is bound on pickup, so it never trades). Real players only, once per window, never over an item already placed, and a player who already carries a healthstone gets no second one. `host/TbAddonTrade.cpp` tick, rank choice in `policy/item/ConjuredTradePolicy.h`, decisions in `runtime/policy/class/WarlockPartyStonesPolicy.h`, `AiPlayerbot.AutoShareConjuredOnTrade` (on). With `AiPlayerbot.PartyHealthstones = 1` (default `0`), a party warlock gives its own Healthstone to bots that have none between pulls (`give healthstone`). |
| Gear upgrades | `equipment audit` (300 s) plus the `item push result` trigger run `equip upgrades`; a commanded bot self-equips only when `AiPlayerbot.ClaimedBotSelfEquip` (default 1) allows it, and an own alt at level 60 is locked. An explicit equip order always works. Worn gear is never changed in combat. |
| Pool gear top-up | `pool gear top up`, only for a masterless pool bot and only with `AiPlayerbot.PoolGearTopUpOnLevel` on (default 0): one gear pass per level. |
| Pool money top-up | `pool money top up`, only for a masterless pool bot and only with `AiPlayerbot.PoolMoneyTopUp` on (default 0): once per level, a bot under its next class-trainer need is lifted to that need (the trip gate's reserves first), capped at 1 gold per level. Hired, claimed and player-led bots and gold-cheat bots are skipped. |
| Spawn purse | A fresh pool bot's first login seeds its purse from `AiPlayerbot.PoolStartingPurseCurve` (default 0 g at level 1 to 220 g at level 60, interpolated) within +/- `AiPlayerbot.PoolStartingPurseSpreadPercent` (default 50%); only an empty purse is seeded. `.tb pool purse fix [dry]` clamps existing pool bots to the curve's upper bound for their level, skipping claimed, hired, owned, bound and AH system characters. |
| Replaced gear | Every pass that takes a piece off a bot (seed, top-up, hire provisioning and tier kit, `.tb gear set`, `.bot autogear`, `.bot regear`, `.autogear`) calls `ReleaseReplacedItem` (`runtime/ReplacedGear.h`, `host/gear/TbReplacedGear.cpp`). A player-backed bot's piece goes to the bags, then its own mailbox (30 days); a masterless pool bot's piece is cleared. `ThrowawayGearScope` destroys the gear an operation generated itself (a new hire's starting outfit and levelled kit). |
| Vendor trips | `VendorTripPolicy` decides when a bot needs a vendor; `ChooseTravelTargetAction` turns that into a travel destination. |
| Bag pressure | The maintenance strategy has `smart destroy item`, and `bag space` is a registered value; the item-cleaning ladder uses them. |
| Starting kit | Bots are created and dressed by the host (`forever/src/host/pool`, `TbAutogear`, the gear index), not by the legacy factory: `PlayerbotFactory.cpp` is not in the Forever slice. |

## 5. Guards and limits that are active

| Guard | Rule |
| :--- | :--- |
| Ghost rescue | A free bot's ghost is never left dead: after 5 minutes without 5-yard headway toward its corpse or the spirit healer, or 5 minutes dead whatever the walk does, the host moves it to the graveyard and revives it there through the spirit healer's path (no healer NPC needed; a masterless pool bot pays no resurrection sickness). One attempt per death and per 5-minute deadline: a raise that does not end the death (the bot dies again before the host sees it alive, or where it landed) is retried, and a new corpse restarts the bookkeeping. The death clock is the host's own observation (or a newer corpse's ghost time); a body loaded with the character at login, possibly hours old, does not date this death. `GhostRescuePolicy.h`, `BotMgr::GhostRescue`. |
| Combat give-up | A fight with no damage dealt ends: a hostile creature still at full health after 5 minutes in combat is dropped and blacklisted for 5 minutes; a target that is not fighting the bot is dropped after 30 seconds outside dungeons, and that bot leaves its kind alone for 2 minutes (#1153: a mob it cannot reach). The clock runs on the bot's own combat state, so a bot that never reached its target counts too (the `combat stuck` trigger decides it, so a wedged reach that owns every engine tick cannot starve it; the `unstuck` action keeps the same rule). The five-minute window follows the fight, not one creature: swapping to another untouched mob, or a tick with the target cleared, does not restart it; hurting a target, a player fight or a poll gap that shows the fight ended does. A corpse, the bot itself and a target the bot has hurt are never given up this way. `CombatStuckPolicy.h`, `StuckTriggers.h`, `UnstuckAction.cpp`. |
| Stale combat | A creature that keeps a bot in combat with no victim for 10 s (a water mob that reaches nobody) is sent home so the party can rest. Never a boss, a creature players cannot attack, a crowd-controlled one, or a fleeing one: the low-health run for help counts as fleeing, and the 10 s start again when it ends. A creature still passive from a run for help that was cut off gets its own react state back before it is sent home. A passive creature with a script of its own stays while a party member is within 80 yd, and goes home only after 90 s in which nothing attacked the party. For every creature the time starts again at each hit on it or by it (an instant spell, damage over time, area damage, a swing at a training dummy), counted by the core's damage hook (`StaleCombatMobPolicy.h`, `StaleCombatHitLog.h`). |
| Graveyard peace | An open-world PvP seeker starts no fight while it or its target stands within 80 yd of a spirit healer of either faction; a fight already under way still answers attacks. |
| Stuck rescue | The registered `unstuck`, `hearthstone` and `repop` actions and the `move stuck` / `move long stuck` / `combat stuck` triggers form the rescue chain; `nopath` walks feed it. The long-stuck chain and a living bot's `repop` are world repairs and do not run inside a dungeon or raid (the party's run or the instance entrance owns the way out); a dead bot keeps its repop recovery. `StuckRescueMayRelocate` in `LongStuckRescuePolicy.h`. |
| Health and mana lines | `AiPlayerbot.LowHealth` (50), `AiPlayerbot.MediumHealth` (70) and `AiPlayerbot.MediumMana` (40) are the shipped defaults; many triggers read them instead of hard-coded numbers. |
| Sight | `AiPlayerbot.SightDistance` (60 yd) bounds the party-help scan and several travel and loot checks. |
| Chat gate | A bot whose activity is off ignores all chat; one that is not recording messages accepts orders only. The gate is published per bot for the packet hook and refreshed at most every 30 s. `PlayerbotAI::PublishChatGate`, `runtime/BotChatGate.h`. |

For player-facing consequences and troubleshooting, see [Known Limitations & Quirks](../play/known-limitations.md).

## 6. Chat rows from the Turtle build

The Turtle build kept a branch of strategy rows that talk: generic say rows, idle suggestions, role-play AI chat, guild-order rows and the hunter's ammo lines. Each was checked against this build. The say, ammo, suggestion and role-play rows became opt-in features; the guild-order rows stay host-run, with the reason below.

| Turtle row group | Turtle source | This build |
| :--- | :--- | :--- |
| Generic say rows: `critical health`, `low health`, `low mana`, `ranged medium aoe` -> `say::<condition>` | `strategy/generic/SayStrategy.cpp`, `strategy/actions/SayAction.cpp` | Ported as the `say` strategy and a native `SayAction` (`actions/SayAction.cpp`), opt-in with `TortoiseBots.Chat.Say` (default 0). The host owns the switch and the text (`host/TbBotSay.*`), the rules are core-free (`host/TbBotSayPure.h`): four rows, three English lines each, one line per bot per 30 s in `/say`. The triggers were already registered. |
| Hunter ammo say rows: `low ammo` -> `say::low ammo`, `no ammo` -> `equip ammo` + `say::no ammo` | `strategy/hunter/HunterStrategy.cpp`, `HunterLowAmmoTrigger` | Ported with the same switch. The trigger and its registration came back with the rows. A pool bot with the item cheat is refilled every tick, so the low-ammo row mostly speaks for a grouped player-owned hunter whose carried ammo drops under 100 rounds; the no-ammo row needs no party but only fires in the moment the equipped stack is gone while other ammo sits in the bags. `no ammo` keeps `equip ammo` first, as in the Turtle row. |
| Suggest rows: `often` -> `suggest what to do`, `often` -> `suggest trade` | `strategy/generic/EmoteStrategy.cpp`, `SuggestWhatToDoAction.cpp`, `BroadcastHelper.cpp` | Ported as the two `EmoteStrategy` rows and `actions/SuggestAction.cpp`, opt-in with `TortoiseBots.Chat.Suggest` (default 0). The actions rebuild the Turtle choices on this build's own pieces: a level-gated instance from the Turtle list, an unfinished quest through `ChatHelper::formatQuest`, a general line, and a trade-goods stack priced with `ItemUsageValue::GetBotSellPrice`. The host owns the switch and the text (`host/TbBotChat.*`, rules in `host/TbBotChatPure.h`): `/say` only, one line per bot per 5 min across both rows, a real player in say range, free pool bots that are not grouped or instanced. Channel posting and the `BroadcastHelper` text tables are not rebuilt. |
| Role-play AI chat: `rpg ai chat` | `strategy/generic/RpgStrategy.cpp`, `RpgAIChatAction` | Ported as the `rpg ai chat` row and `RpgAIChatAction` (`actions/RpgSubActions.cpp`), opt-in with `TortoiseBots.Chat.Rpg` (default 0). The Turtle action ran a language model and let the NPC answer; this build says one checked-in line in `/say` and the NPC never answers. `RpgAIChatTrigger` (`triggers/RpgTriggers.cpp`) fires on a unit rpg target, a real player in say range and the switch; the action spaces bots five minutes apart. No network call, endpoint or prompt store. |
| Guild-order rows: `guild order vendor`, `guild craft order`, `guild order buy`, `guild order take mail`, `guild disenchant service`, `guild order deliver`, `guild enchant order` | `strategy/generic/GuildStrategy.cpp` | Not strategy rows here, and not ported as rows: guild orders run in the host (`host/TbHostGuildOrders.*`, `host/TbHostGuildOrder*`, the store `tortoise_bots_guild_order`), which is where the supply chain, permissions and delivery live. The seven legacy action classes are not compiled in the live slice build, and the slice registers none of their names; a `GuildStrategy` carrying them would be dead rows next to the host tick that already drives every step. See [Guild supply](guild-supply.md). |

### Tank face-away positioning

The generic `tank face away` action uses a centroid of live nearby creatures whose current victim is the tank, rather than the selected target alone. The existing attacker set is bounded to 64 entries and at most 16 nearby held enemies; larger crowds or moving held enemies defer the sidestep. Same-map, same-floor party members within 50 yards supply the party centre; held enemies within 15 yards and 5 vertical yards constrain the position. Dormant creatures and mobs on other tanks do not contribute.

The trigger and action share the same fresh eligibility read, including tank strategy, stay/wait-for-attack, held current target and melee/stationary guards. The action keeps four seconds between successful move orders across target switches and deaths, and prefers the previous flank by a two-yard movement-cost margin for 30 seconds. Single-target candidates retain the existing 108-degree flanks; a point directly opposite the party is also considered. A resolved endpoint must remain in melee reach of all included enemies, keep the party outside their frontal half-planes with a small angular margin, and leave every included enemy in front when the tank faces any one of them. The straight segment may not cross a held enemy or put the held enemies on opposite sides of the tank. Ground/LOS/boss-anchor clipping is followed by another geometry check, plus creature-aura keep-out. A navigation path that bends away from this straight segment still needs live validation. No safe candidate means no face-away move and a three-second retry backoff before another action snapshot or LOS search; ordinary combat movement remains available. `AiPlayerbot.TankFaceAway` defaults on; set it to `0` and restart to disable this action. Both trigger and action refuse a marked dungeon-run hold/stand even when its combat stay strategy is absent.

This is a module movement policy, not a change to core attacks, taunts, rage or the separate raid `tank_face` action. The sidestep sets the tank's facing toward its target on launch, and the generic `not facing target` row turns any stationary bot auto-attacking in melee back to an in-melee target behind it without interrupting casts, channels or a facing turn already in progress. The pure geometry fixtures and compiled production-action seam cover target switching, settling, unsafe endpoints and explicit holds; neither is a live navigation/balance test.
