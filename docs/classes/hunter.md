---
id: classes-hunter
title: Hunter Bot Guide
category: classes
summary: Complete guide to Hunter bot AI, pet management, ranged rotations, melee Survival, and Aspect of the Viper logic.
tags: [classes, hunter, dps, ranged, pet, melee]
relates_to:
  - classes-overview
---

# Hunter Bot Guide

Hunters deliver consistent ranged physical damage, pet management, crowd control via traps, and melee-weaving Survival combat.

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Beast Mastery** | Ranged DPS | Pet empowerment, high physical damage, and enrage burst. |
| **Marksmanship** | Ranged DPS | Heavy ranged shot rotations, party attack power, and *Trueshot Aura*. |
| **Survival** | Ranged DPS | Front-line melee strikes and trap talents (keeps the full ranged shot kit and weaves melee). |

---

## What the bot does in combat

### Beast Mastery & Marksmanship (Ranged DPS)
- Opens with *Hunter's Mark* and *Auto Shot*. With a living tank in the group the mark goes only on the mob the tank is fighting.
- *Auto Shot* needs a bow, gun or crossbow in the ranged slot and matching arrows or bullets in the bags. Eligible pool and hired bots can get matching ammunition from the module; the item cheat tops it up while playing. Your own character gets no automatic ammunition. A hunter below level 5 whose ranged slot is empty can get the starter bow back. A hunter with no ranged weapon logs one line on login and fights in melee until it gets one.
- Free starter ammo and refills use an empty slot in the matching quiver or ammo pouch first, then other bags.
- A bot takes a weapon of the other ammunition kind by itself only when it can feed it: where the server refills its ammunition (the `item` cheat, outside a dungeon run, with a bag slot free for the new stack) it swaps freely; a hunter without that cheat, or in a run, stays with his kind of ammunition until he has 100 rounds of the other (or his worn weapon cannot shoot).
- Fires *Aimed Shot* (once trained, within range) and *Arcane Shot* on their own cooldowns. With *Aimed Shot* known, *Arcane Shot* stays on cooldown while mana is above the low-mana line (`AiPlayerbot.LowMana`).
- Beast Mastery hunter bots cast *Summon Hawk* by default on ForeverCore 0.1.45 or newer. It shares *Arcane Shot*'s
  cooldown and avoids targets under breakable crowd control. On older cores, leave `AiPlayerbot.HunterSummonHawk`
  at `0` because the server can stop.
- Marksmanship hunter bots use *Sniper Shot*, a 4-second cast with its own 15-second cooldown, while *Aimed Shot* is
  cooling down and *Arcane Shot* is either cooling down or held back for mana.
- Uses *Steady Shot* as a filler when it is trained.
- Uses *Multi-Shot* only when the splash around the target catches a second fighting enemy, and never into a crowd-controlled mob standing beside it.
- Channels *Volley* against grouped mobs, cancelling the channel if fewer than 2 mobs (not counting enemies immune to it) remain in the area. *Volley* is not started while a mob under the party's crowd control stands in its area (8-yard blast plus 2 yards, 5 yards for a sheep), and the running channel is looked at every half second with the same reach: it stops when a crowd-controlled mob comes inside it or when no enemy that fights the group has stood in the blast for 1 second. It is also not started while an enemy the group is not fighting yet stands inside the blast plus 2 yards. *Flare* does no damage and is never held back. Every rank may be cast at a hostile target (the cast gate used to refuse it as a friendly spell).
- *Multi-Shot* and *Volley* respect the 50% [party threat back-off](overview.md#shared-bot-behaviors).
- In party fights against ordinary enemies, *Volley* comes before filler once at least three enemies in the blast are [held by the party](overview.md#shared-bot-behaviors) and the hunter has enough mana and ammo.
- The hunter can move *Volley* away from a controlled enemy and still hit three. An enemy outside the fight can still stop the cast.
- Without a living tank present, hunters use the usual *Volley* rules.
- Keeps *Serpent Sting* ticking on high-health targets (skipping targets near death).
- Replaces Serpent Sting with *Viper Sting* when the hunter's mana is below 50% and the target has mana (10% or more); a `.bot choice <bot> sting ...` order overrides this gate.
- [`.bot choice <bot> sting <serpent|scorpid|viper|auto>`](../play/commands/bot-panel.md#choices) orders one sting per hunter: it goes on any target without a sting, and the automatic Serpent and Viper rows stand down while it is set.
- Beast Mastery uses *Bestial Wrath* in hard fights or against [healthy bosses](overview.md#shared-bot-behaviors).
  *Rapid Fire* fires for all specs on cooldown.
- Switches between *Aspect of the Hawk* for damage and *Aspect of the Viper* when low on mana. While its own *Volley* runs over enough enemies, every aspect change waits for the channel; low health and a player's order still cut it. On ForeverCore no trainer teaches the Viper (415423), so the switch only fires for a hunter that has been given the spell (see [Custom abilities](#custom-abilities)). [`.bot choice`](../play/commands/bot-panel.md#choices) orders one aspect per hunter instead; the Hawk upkeep and the low-mana Viper switch both stand down.
- Threat handling (Feign Death, Disengage, multi-mob kiting): see [Threat drops](#threat-drops).

### Survival (Melee / Ranged Hybrid)
- Fights at range with the full shot kit and weaves melee strikes when enemies close in.
- On Forever, the Survival hunter casts *Strider Kick* whenever a mob is in melee reach; the row exists only in the Forever build. No trainer on this core teaches the spell and the automated `.tb train` pass did not apply it, so a pooled bot needs `.tb learn` before the row can fire.
- Uses *Raptor Strike* and *Mongoose Bite* on cooldown without requiring a dodge proc.

### Dead-Zone & Melee Weaving
- If enemies close inside Auto Shot minimum range, ranged hunters trade into melee using *Wing Clip*, *Raptor Strike*, and *Mongoose Bite*, then step back out.
- Switching to melee ends the walk to shooting range. Hunters can start that walk again after switching back to ranged attacks.
- In the melee kit the hunter always swings: the kit's own attack row arms the auto-attack, so *Raptor Strike* and *Mongoose Bite* (both on-next-swing) land even while the pet or a tank holds the mob's attention.
- When stepping out to shooting range, the hunter prefers a spot with line of sight to its target that steers clear of unpulled hostile packs and enemies approaching from the sides or behind, fanning out away from threats. The step always names why each candidate point was refused (`idlePack`, `sight`, `path`, `tether`, `floor`, `tooNear`) in its log line and the run trace. With `TortoiseBots.Run.HunterStepOutRealRange` on (off by default, only in a bot-led dungeon run and never a raid) it also judges sleeping packs by their real 3D waking range, floor height and line of sight along the whole walk and waits 1 s after a failed attempt.
- If every step back is refused with that setting on, the hunter checks two rings around the target, 1.5 and 5 yd beyond minimum shot range, measured edge to edge. It tries the shortest safe walk first, up to 25 yd, and stays clear of other enemies' melee reach along the way.
- The ring search runs at most every 3 s per hunter and counts as part of the same step attempt. Its log records the search and refusal counts. When the hunter cannot move, a separate event names the reason at most every 5 s.
- In a player-led five-player dungeon, both step-out moves stay within 27 yards of the living tank, counting height, or move closer if the hunter is already farther away.
- In bot-led dungeons with `TortoiseBots.Run.OwnStepsShutDoors` on, a shut door can block a route. When trying another
  step back, the hunter prefers the best spot at least 60 degrees from each blocked direction. The limit is three spots
  with the real-range setting off.
- With `TortoiseBots.Player.KeepClearOfIdle = 1` (the default), hunters in a five-player dungeon you lead check the
  whole step out of their dead zone for sleeping groups and prefer clear spots closer to you or the healer.
- With `TortoiseBots.Player.HunterDeadZone = 1` (off by default, a trial switch), hunters in a five-player dungeon you lead get the step-out and melee cures of the two bot-led run switches: they wait 1 s after a step that did not move, try points around the enemy, and after three attempts use melee or walk at most 8 yd into melee reach. It works only while another party member holds the enemy. With stay, hold position or your attack order the hunter does not move in any new way, but can still swing at an enemy in melee reach.
- With `TortoiseBots.Run.HunterStuckMelee` on (off by default, bot-led dungeons only), a hunter still inside Auto Shot's minimum range after three attempts to step out can melee an enemy already held by another party member. In melee reach, the hunter faces and swings at the enemy and can use Raptor Strike and Mongoose Bite with the ranged kit.
- Outside melee reach, the hunter tries a direct walk of at most 8 yd into reach. The hunter refuses a path that crosses a shut door or ledge line, wakes idle enemies, leaves the stand or fight tether, or ends in a harmful ground effect. A refused walk is checked again after 3 s.
- The hunter stops closing in when the enemy moves into shooting range or starts attacking the hunter. After 10 s from the first attempt to step out, another attempt to move out to shooting range takes priority.
- In a party, an open-world hunter walking in sight holds while its path would pass within aggro distance of an idle hostile pack; in dungeons the approach steps back to a pack-safe spot when one exists and still fights when none does.
- When a target is out of line of sight, the hunter moves (rate-limited) to the nearest walkable spot with clear line of sight inside shooting range (outside the dead zone); if none is found after a few tries (or on the first try when the target is already inside minimum range), it switches to melee and closes in.
- The bot switches back to ranged attacks once the mob is pulled off the hunter by the tank or pet, or is rooted (and any active no-LOS melee fallback episode has cleared) — not on distance alone.

### Threat drops
- When the mob the hunter is fighting is on the hunter itself (or about to be) and stands in melee reach, and a living tank is in the group, the hunter casts *Disengage* to drop off the mob's threat list so the tank can take it back. *Disengage* does not move the hunter and is not used as an escape.
- Drops threat more heavily with *Feign Death* upon reaching medium threat. Every Feign Death the bot casts in combat (this one and the boss victim's escape) is held back while any enemy that has the hunter on its threat list has no other living group member on it, and no pet of one or of the hunter: the enemy would evade and the fight would reset. It needs no victim for that (a training dummy counts). This holds for a hunter without a group too, and there is no exception for a lost fight.
- In a dungeon a player leads, a ranged hunter that stood up from its own *Feign Death* less than 4 seconds ago does not walk to the fighting leader while the leader is in *Auto Shot* range and in sight: it stays and picks a target from where it stands.
- When two or more mobs are on the hunter itself, it stops trading: *Wing Clip* on the nearest attacker and a step back out to shooting range, then shoots the mobs chasing it (repeating until the tank takes them back or they die).

<details>
<summary>Pet management and lifecycle details</summary>

- **Lifecycle:** Hunters obtain their pet at level 10; pool hunters logging in below level 10 give up any previously seeded pet, while player-owned or adopted hunters keep theirs.
- A newly summoned pet that appears more than 30 yards away, more than 5 yards above or below the hunter, or out of the hunter's sight is moved beside the hunter once. A normal summon is left alone, and a replacement pet is checked again.
- Automatically summons, feeds, and revives pets out of combat.
- With `TortoiseBots.Run.HunterLoneWolf` on (default `0`), a hunter that knows Lone Wolf dismisses its pet out of combat and does not call, revive or initialize one, nor receive an automatic starter pet on login or level-up, so the talent's +20% damage bonus is not zeroed by an active pet. A dead pet already out is revived once so it can be dismissed; dismissal waits while the pet is fighting a hostile creature, and combat itself is unchanged. An explicit player pet order wins: an ordered pet or a `pet call` request is kept until a follow or dismiss order. The key is read on every tick, so `.reload config` applies it without a restart.
- A revive that ends with the pet still dead (the pet was only in its stable slot) waits five minutes before the next try instead of repeating every mana cycle; a revive that works clears the wait at once, so resting and travel keep their turns in between.
- A pet slot that names a pet which is not out — a summon that never reached the world, or a pet the core left behind on a teleport — is not treated as having a pet: once no load can still be in flight, the hunter calls the pet back instead of standing petless.
- When the pet is already fighting a hostile creature while the hunter is out of combat — for example after *Feign Death* dropped the hunter's combat and threat — the hunter attacks the pet's target again and rejoins the fight.
- Sends pets to attack the primary target, holding them back for about two seconds after the group enters combat so a grouped tank can build a lead first (solo hunters and tankless groups send the pet in at once).
- Casts *Mend Pet* below 40% in combat (channeled, below rotation shots in priority) and below 70% out of combat.
- Controls pets in Defensive stance. Solo hunters keep *Growl* on autocast; when grouped with a tank, *Growl* is automatically disabled and the pet uses *Cower* on the mob it holds on threat spikes — as soon as the pet's threat on the target passes the tank's, before the mob turns on the pet.
- When an enemy is crowd-controlled, pets are strictly prevented from attacking the controlled target (except a skull-marked focus target).

</details>

---

## Custom abilities

- **Aspect of the Beast:** manual only (`.bot choice <bot> aspect beast`); on ForeverCore the class-line autotrain teaches it (13161).
- **Aspect of the Viper:** a hunter aspect that trades damage for mana regeneration; the bot switches to it when mana is low and back to *Aspect of the Hawk* once mana recovers. On ForeverCore no trainer row, preset or class-line pass grants the client's Viper (415423), so a pooled hunter never switches; a GM can teach it with `.tb learn <bot> 415423`, and only a hunter that knows it reaches the low-mana row.
- **Aspect of the Wolf:** Not on ForeverCore yet.
- **Lacerate:** the client's Lacerate on ForeverCore is a pet ability (Survival-line ranks); the hunter's own `lacerate` action has no trigger, so the bot never casts it itself.

---

## Utility & interrupts

- **Enrage Dispel:** Dispels enrage with *Tranquilizing Shot* via the dispel-enrage trigger.
- **Crowd Control:**
  - Deploys *Freezing Trap* on assigned crowd control marks; with `auto cc` on (the default for a real player's party) it also traps a loose extra attacker on its own — a non-tank attacker the tank is not on, above 80% health, not dotted and not already held by another crowd control — and walks into reach to lay the trap. The damage dealers leave a frozen mob for the tank's target or the next valid one. The trap freezes only a mob that walks over it.
  - In a dungeon you lead, a hunter is careful about a target it picked itself. It walks to lay a *Freezing Trap* only when the target is at most 8 yards away and the walk wakes no sleeping group; otherwise it keeps shooting. It stops such a walk when this is no longer true. An enemy that runs at it from close by gets the trap where the hunter stands. On your mark or your order it walks as before.
  - In bot-led dungeons with `TortoiseBots.Run.OwnStepsShutDoors` on, hunters stop a Freezing Trap step after three routes
    are blocked by shut doors. If no shut door blocks a route, they can try every spot around the target.
  - Casts *Scare Beast* on assigned CC marks only; it sends the beast running, so the automatic pick does not use it.
- **Combat Traps:**
  - Lays *Immolation Trap*, *Frost Trap*, or *Explosive Trap* straight in combat, without *Feign Death*, from the level it knows the trap. *Immolation Trap* is placed only on an enemy that lives at least 15 seconds, when the walk takes at most 2 seconds and no crowd-controlled enemy stands in the trap's reach. Other combat traps are laid only where an enemy sets them off (about 2.5 yards, plus the enemy's size) or walks over them on the way to the hunter. The traps share one 30 second cooldown: *Freezing* wins, then *Explosive*, *Frost* and *Immolation*.
  - *Freezing Trap* is not laid under or on a mob the party is hitting or one with damage over time on it.
  - Until the core is fixed, hunter bots skip *Explosive Trap* while grouped in a dungeon or raid because the trap's blast can hurt the hunter and allies. They can still use it solo or in the open world.
  - If you order *Explosive Trap* in a dungeon or raid group, the hunter explains the risk without stopping.
- **Snares:** Uses *Concussive Shot* and *Wing Clip* to slow fleeing or pursuing enemies.
- **Flare:** a hunter with *Flare* learned throws it at the ground where a stealthed or invisible enemy was last seen — in combat as a high-priority row and out of combat as a normal one — revealing a stealthing rogue or druid. It only throws when an enemy that fights the group (or that was seen in the last 10 seconds) is hidden now and its last seen spot is within 30 yards, remembers spots only for the attackers it already tracks, and never throws without such an enemy.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever hunters on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Beast Mastery / Marksmanship / Survival) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Beast Mastery** | Ranged DPS | `31 / 20 / 0` | Bestial Wrath, Frenzy, Intimidation, Unleashed Fury, Careful Aim. |
| **Marksmanship** | Ranged DPS | `5 / 41 / 5` | Trueshot Aura, Mortal Shots, Barrage, Sniper Shot, Rapid Recuperation. |
| **Survival** | Ranged DPS | `5 / 14 / 32` | Predator's Edge, Expose Prey, and Lacerating Strikes at level 60 in place of one rank of Improved Stings. |

---

## Class settings

- [`AiPlayerbot.HunterCarveInReachOnly`](../server/settings/class-behaviour.md#aiplayerbothuntercarveinreachonly): When the hunter has Carve, only uses it on a target already in melee reach. Off by default.
- [`AiPlayerbot.HunterViperOnLowMana`](../server/settings/class-behaviour.md#aiplayerbothunterviperonlowmana): Lets hunters swap to Aspect of the Viper when low on mana. On by default. On ForeverCore no trainer teaches the spell (415423), so a pooled hunter stays on Hawk until a GameMaster grants it with `.tb learn`.
