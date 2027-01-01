---
id: classes-overview
title: Class AI & Roles Overview
category: classes
summary: Summary of the nine Vanilla classes, spec detection, combat roles, and shared behaviors in TortoiseBots.
tags: [classes, overview, roles, specs, combat]
relates_to:
  - classes-warrior
  - classes-paladin
  - classes-hunter
  - classes-rogue
  - classes-priest
  - classes-shaman
  - classes-mage
  - classes-warlock
  - classes-druid
---

# Class AI & Roles Overview

Bots cover all nine Vanilla classes. Bots with automatic talents spend their points along their assigned spec's preset build. Bots with existing talents can fight in the spec those talents indicate. The presets are built from the level-60 picks of Forever players for each spec (aotc.gg, read 2026-11-24).

## Supported Roles & Classes

| Class | Tank | Healer | Melee DPS | Ranged DPS | Crowd Control (CC) | Interrupts |
| :--- | :---: | :---: | :---: | :---: | :--- | :--- |
| **[Warrior](warrior.md)** | Prot | - | Arms, Fury | - | Intimidating Shout, Concussion Blow | Shield Bash, Pummel |
| **[Paladin](paladin.md)** | Prot | Holy | Retribution | - | Hammer of Justice, Repentance | Hammer of Justice, Repentance |
| **[Hunter](hunter.md)** | - | - | - | BM, MM, Survival | Freezing Trap, Scare Beast | None |
| **[Rogue](rogue.md)** | - | - | All Specs | - | Sap, Blind, Gouge | Kick |
| **[Priest](priest.md)** | - | Holy, Disc | - | Shadow | Shackle Undead, Psychic Scream | Silence (Shadow), Chastise |
| **[Shaman](shaman.md)** | - | Resto | Enhancement | Elemental | None | Earth Shock |
| **[Mage](mage.md)** | - | - | - | All Specs | Polymorph | Counterspell |
| **[Warlock](warlock.md)** | - | - | - | All Specs | Fear, Banish | Spell Lock (Felhunter) |
| **[Druid](druid.md)** | Bear | Resto | Cat | Balance | Entangling Roots, Hibernate | Bash |

---

## Spec Detection & Strategy Selection

The bot counts spent talent points in each of its three class trees. The tree with the most points picks the combat strategy. Hybrid classes also read stance, form, and gear to confirm the role.

A player can override the result with `.bot role <self|bot> <tank|healer|dps|clear|spec>`, and with `.tb role <bot> <tank|healer|dps|none>` for bots they own or hire, guild bots they control, and unowned bots they master, command or lead; a GameMaster has the same write in `.tb role <bot> <tank|healer|dps|none>` and `.tb spec <bot> <tab|spec|none>`. The forced role also picks the tree the bot's gear is scored against, so a role change re-targets stat weights and upgrade scoring without a respec. A class-spec word or forced spec tab sets the tree itself; a later role order can supersede it.
Without an override, role detection uses:
- Party composition, stance or form, and tanking gear. A warrior's stance is the tank read from level 10 (Defensive Stance); a shield alone is the starter read below that level, so a shield left from a cleared tank order does not keep a warrior a tank.
- A feral druid plays Bear only when given the tank role; otherwise it plays Cat.
- ForeverCore has no dedicated shaman tank specialization. The bot role commands accept tank orders for warriors, paladins and druids.

### Equipment scores

| Choice | What it read before this change |
| :--- | :--- |
| Bag upgrades and autogear | Item stats and selected equip effects from the core spell data. Weapon critical strike and hit or crit rating auras could be missed. |
| Hire tier | A fixed kit uses the tier table. Varied kits score the table piece and alternatives with the same reader as autogear. |
| `.tb gearup` | The old role score read item stats, armour, weapon damage and implicit caster power. It skipped equip spells. |
| Loot rolls | The upgrade check used the shared score. The separate check for which party member fits the item read primary stats and selected spell and tank effects. |
| Quest rewards | The equip check and the gain over the worn piece used the shared score. |

The shared score uses the existing talent weights. Missing weights use conservative guesses where the kit can use the stat. One percent physical hit or crit is worth 10 points of attack power, including feral attack power for bears that build threat with [Primal Bite and Lacerate](druid.md#custom-abilities). One percent spell hit or crit is worth two points of spell power and one mana per five seconds is worth one point of spell power when those weights are missing, based on the [damage spells and mana use in the caster and healer kits](shaman.md#what-the-bot-does-in-combat). These ratios are guesses and do not model hit caps.

| Item | Before | After |
| :--- | ---: | ---: |
| Band of Accuria (17063), modeled hit effect | 0 | 72 |
| Blackhand's Breadth (13965), modeled critical strike effect | 0 | 92 |
| Nightslayer Shoulder Pads (16823), modeled critical strike rating | 0 | 46 |
| Talvash's Gold Ring (9538) | 10 | 10 |
| Monkey Ring (6748) | 28 | 28 |
| Tiger Band (6749) | 14 | 14 |
| Wingblade (6504) | 442 | 442 |
| Scepter of the Abandoned (271216) | 402 | 402 |
| The Stitcher (279874) | 426 | 426 |
| Hammer of Orgrimmar (15445) | 342 | 342 |

These are offline Subtlety scores. The first three rows show only the modeled contribution of a 20-point hit rating aura, a 2% weapon crit aura and a 14-point crit rating aura. Confirm the actual spell and stat rows in game. The other rows use the shipped Forever gear snapshot and show the score from its recorded stats and weapon damage, before any spec or proficiency checks.

At level 20, a Discipline priest wearing Greenweave Sash (9766) scores it and Rotmender's Sash (286980) at zero in the snapshot. The old armour tiebreak could take the latter for 22 armour over 20. The strict tie rule keeps the weaker worn sash.

---

## Shared Bot Behaviors

Bots without a real player as master can use offensive cooldowns on world bosses and dungeon-plan bosses above 25%
health. These casts wait through tank pull delays, threat back-off, boss damage holds and a passive order.
This also applies to *Berserking* and *Blood Fury*. Each ability still has its usual opportunities in other fights.

With the `behind` strategy, a solo bot chases straight behind the enemy. Group spots are evenly spaced within 50 degrees of straight behind and turn with the enemy.
The bot the enemy is attacking uses its normal chase.
Melee bots immediately try their normal approach when their rear spot or the route to it is blocked.
Bots adjust their rear spot once the enemy turns far enough to move them outside the spot's three-degree tolerance.

| Subsystem | Trigger | Bot Behavior |
| :--- | :--- | :--- |
| **Resting & Recovery** | Out of combat, health or mana low. | Sits and eats or drinks to recover. A low-mana healer finishes its drink to the stop line before medium/almost-full top-ups; critical and low health still heal at once. See [Combat settings](../server/settings/combat.md). |
| **Buffs & Imbues** | Buff missing on self or party member. | Recasts class buffs, seals, auras, and weapon poisons out of combat. |
| **Targeting & Assist** | Tank or party leader engages. | Assists the leader's target and leaves crowd-controlled mobs alone. |
| **Finishing Runners** | Enemy mob flees below 30% health. | Ranged DPS finish within spell range; eligible melee close distance. See details below. |
| **Threat Back-Off** | AoE threat at 50% of the tank's, single-target threat at 80% of the tank's and rising. | Pauses high-threat spells until threat stabilizes. Controlled by the `threat` strategy. |
| **Healer Off-DPS** | Party stable (heal target at or above 90%), own mana above the fight reserve, and the mob already fighting the group. | Contributes damage; healing always wins. Controlled by the `offdps` strategy. |
| **DPS Off-Healing** | An ally drops into a wound band (see below). | Casts emergency heals instead of attacking. Controlled by the `offheal` strategy. |
| **Spell Downranking** | Friendly target wounded but not in critical danger. | Casts the lowest rank that covers the missing health. |
| **Healer Positioning** | Party member out of heal range or line of sight. | Moves toward the tank or the injured member. |
| **Dispelling** | An ally needs a dispel. | Walks into range for a dispel only when the bot can pay its mana cost. |
| **Looting & Gathering** | Corpse or nearby gathering node. | Pool and party bots approach corpses, loot quest items, and roll on group loot. |

### Combat mana recovery

Below `AiPlayerbot.MediumMana` (40% by default), a bot with a mana pool uses its best ready mana potion from its bags.
It saves the potion when the last enemy is a non-boss below the critical-health line (20% by default). Emergency
heals take priority. The bot saves the shared two-minute cooldown for a healing potion at critical health. Bot-led
dungeon tanks keep their earlier healing-potion line while run stocking is enabled.

From level 50 the bot can also use a *Dark Rune* it carries below the medium mana line while above 1,000 health.
Mages save the rune while a mana gem is ready. The `potions` behavior switch controls automatic use, and a player's
own bot uses the items it carries.

<details>
<summary>Runner finishing, threat back-off, off-DPS, downranking, and healer positioning details</summary>

### Finishing Runners

When an enemy mob flees below 30% health (fleeing or fleeing for help, still in the fight, and not feared or crowd-controlled):
- Ranged DPS finish the target within spell range (plus a small slack).
- Melee bots, the tank included, chase it up to 25 yards from where they stood when the fight started.
- In a dungeon run, no chase goes further than 30 yards from where that step's first fight started, and that spot is kept for the whole step: a chase that re-enters combat does not move it. A runner that draws within another, unpulled pack's aggro reach (plus 8 yards) is left alone, and the fight counts as fruitless. The bots' own finish pick reads the same pack rule, so they drop such a runner that tick, and a chase order already out is withdrawn: the tank holds its mob and the rest come back to it. A pack read that does not answer within 2 seconds does not hold the fight on an empty order. Groups outside a run have no such bound beyond each bot's own reach.
- During `stay` holds, melee bots hold position while ranged bots shoot within spell range.
- Healers never chase runners.
- The active runner is kept until it dies or escapes, and crowd-controlled targets are never chased.
- In a dungeon run, a bot lets a fleeing enemy go when following means dropping more than 6 yards down or losing the path. Stairs and slopes are still chased, and so is an enemy the player ordered the bot to attack. The enemy is left alone for up to 30 seconds. Pool bots and normal groups are not affected.

### Party Threat Back-Off

In groups with the `threat` strategy active, damage dealers watch their threat against the tank. AoE threat at 50% of the tank's pauses area spells (*Volley*, *Multi-Shot*, *Blizzard*, *Flamestrike*, *Rain of Fire*, *Chain Lightning*) until threat stabilizes. Single-target threat pauses nukes only once it is climbing to pass the tank (at or above 80% with a rising trend), not on a flat 80% reading. The back-off protects a tank's hold, so it applies only to an enemy a tank has (threat on it, or the enemy hits the tank) or could take soon (a living tank within 30 yards of it). An enemy no tank claims, such as one on the caster himself with every tank far off, is fought as usual. *Innervate* is never held by the back-off. Boss-specific threat-successor rows (`ai_boss_tactic` kind `threat_successor`) use the raid's tank assignments, as on Patchwerk. Other bosses use the highest tank threat as the reference, including those immune to taunts. On a taunt-immune target, with or without the row, the back-off also holds in a commanded group while the mob hits a member; elsewhere it still yields.

Enemy-area spells (*Blizzard*, *Volley*, *Rain of Fire*, *Hurricane*, *Flamestrike* and the like) are not cast while an enemy the group is not fighting yet (hostile or neutral, awake; not a critter, totem or pet) stands inside the blast plus 2 yards. For an area around the caster (*Arcane Explosion*, *Whirlwind*, *Holy Nova*, *Blade Flurry*, *Sweeping Strikes*) this holds only for bots that are not the tank: a tank keeps *Thunder Clap*, *Demoralizing Shout*, *Consecration* and *Swipe*. They are also not cast while a crowd-controlled mob stands there (plus 5 yards for a wandering sheep). A running area channel is looked at every half second with the same reach and stops when crowd control comes inside it or when too few enemies the spell can damage have been fighting the group inside the blast for 1 second. Blizzard and Rain of Fire need two enemies in the blast to keep channeling. Enemy players and their pets never hold a spell back. A cone (*Cone of Cold*) only counts what stands in its angle, and a mage or priest hit in melee still uses *Frost Nova* or *Psychic Scream* beside a neutral creature. A running channel stops for crowd control only 2 yards deeper inside than where the cast would be refused. Enemies immune to the spell or its school do not count towards the "3 or more enemies" rows. A player's direct order (`do blizzard` or `cast`) is carried out, and for the first 3 seconds of the channel it started, too few targets do not stop it (an idle pack has not been pulled yet); crowd control in the blast still does. While a bot's own area channel runs over enough enemies, its own harmful spells wait, and so do its self mana recovery (Life Tap, Evocation, mana gem, mana potion, dark rune) and a new cast of the same area spell; a player's order, an escape, a low-health item or an assigned interrupt still goes.

In ordinary fights with a living tank, *Blizzard*, *Flamestrike*, *Volley* and *Rain of Fire* look for at least three held enemies and keep loose enemies out of the blast. Outside bot-led runs, a party pet can also hold enemies for these spells, as can a real player who is above half health, has at least three enemies attacking them, and is playing a damage role. When the linked-death rule is enabled, the blast also avoids enemies that must stay alive until their group is ready to die together.
For these casts, bots with the `threat` strategy wait if they have at least 50% of the holding pet's or player's threat on any enemy in the blast. For tank-held enemies they use the usual tank threat check.

### Raid Healing

- Level-60 raid healers can start a heal before a boss's estimated next melee swing and keep casting while the damage is still expected.
- Unassigned level-60 raid healers keep their place in the healing order while casting and can split equally urgent wounds among themselves.
- Druids and priests save *Rejuvenation* and *Renew* on non-tanks above 85% for allies with attackers or periodic damage.
- Holy paladins try *Flash of Light* first for routine healing on non-tank allies without attackers.

### Healer Off-DPS (`offdps`)

Healing specs get `offdps` by default (Discipline and Holy priests, Restoration shamans and druids, Holy paladins). When it is on, the healer only attacks when every condition holds:
- Nobody needs healing: the heal target (worst-off member, tank favored) is at or above 90% health (`AlmostFullHealth` default).
- The healer's own mana is above the fight reserve: 85% in hard fights, 70% in even or easy fights, 95% in raids.
- The mob already fights the group (or the player explicitly ordered the attack); healers never open on a fresh mob.
- No ordered pull is walking in.
- Bots with a combat healing strategy in a player's dungeon group pause mana-costing damage spells, including Holy Strike,
  while five or more enemies attack party members or their pets. Casts on allies, including healing Holy Shock, keep
  their usual rules, as do wands, Holy Nova, interrupts, dispels, buffs and player attack orders. Judgement stays available
  because it costs little mana.

Damage rows sit at the lowest priority, so any firing heal outbids them. Solo or far from the group, the healer fights like a normal bot; a solo healer whose damage spell can never land walks into melee and falls back to its weapon rather than standing in the fight, and a fight five minutes long in which the healer has not taken a single point off its target is given up however many targets it swapped through, so it walks on instead.

In bot-led dungeon and raid runs, healers use damage spells, wands and melee only from where they stand.
They can still move to heal, avoid danger and follow the party. Healers who are alone or cut off can still move to attack.

What each class casts: priests use *Shadow Word: Pain*, *Holy Fire*, *Smite*, *Starshards*, *Mind Blast* (*Holy Nova* into packed melee, wand when mana is spent); druids cast *Moonfire*, *Wrath*, *Starfire*; shamans use *Flame Shock* and *Lightning Bolt* (*Chain Lightning* into packs); paladins use *Hammer of Wrath* on dying targets, *Holy Shock*, *Judgement* and *Exorcism* on Undead or Demon targets (*Consecration* into packed melee). See the class pages for details.

### DPS Off-Healing (`offheal`)

Damage specs of hybrid classes get `offheal` by default (Shadow priests, Elemental and Enhancement shamans, Retribution paladins, Cat and Balance druids). When it is on, the damage dealer stops attacking and heals once an ally falls into a wound band:

| Class | Ally below 20% (critical) | Ally at 20–50% (low) | Ally at 50–70% (medium) |
| :--- | :--- | :--- | :--- |
| Priest (Shadow) | *Power Word: Shield*, then *Flash Heal* | *Greater Heal* | *Renew* |
| Shaman (Ele/Enh) | - | *Healing Wave* | - |
| Paladin (Ret) | *Lay on Hands* | *Holy Light* | - |
| Druid (Cat/Balance) | *Regrowth*, then *Healing Touch* | *Regrowth* | - |

*Blessing of Protection* on an attacked ally sits in every paladin's class kit at critical priority.
Off-heals outbid damage, so they fire the moment an ally enters a band; outside the bands the bot keeps its normal rotation. Out of combat only the low band (20–50%) heals. Off-heals use the same care as real heals (downranking, no wasteful casts at high health), and are never held back at or below 50% ally health (the `LowHealth` default). A Shadow priest in *Shadowform* skips the medium-band *Renew* while another healer covers the ally; at or below 50% it always heals.

### Switching off-spec behavior on and off

Per bot, use [`.bot behavior <bot|party|raid> offheal|offdps <on|off>`](../play/commands/bot-panel.md#behaviours) (the addon's bot panel shows the switch that fits the bot's current spec), whisper the bot, or use `.tb strategy` (GameMaster):
- `/w <BotName> co +offheal` or `/w <BotName> co -offdps` (`co ?` lists active combat strategies).
- `.tb strategy <bot> co +offdps`, or use `role:<tank|healer|dps>` in place of the bot, for one bot or every bot of a role.
- Changes are saved per bot.
- A spec change (`.bot role <bot> <spec>`, `.tb spec`, `.tb role <bot> <tank|healer|dps|none>`, the addon's role and spec pickers, or a talent respec) sets the new spec's default again: a healer spec gets `offdps` and loses `offheal`, a damage spec the other way round, a tank spec neither. A spec word is refused while a dungeon run, a group fill or the dungeon finder holds the bot's role.
- Server admins set the default with `AiPlayerbot.EnableOffSpecStrategies` (`1` on by default; `0` leaves every bot on its spec kit only). A per-bot switch still wins for that bot.

### Spell Downranking

Healing bots pick the lowest spell rank that covers the target's missing health plus the damage expected during the cast time, to save mana, and never a rank the healer cannot pay: when the top rank is unaffordable, the line is cast at the most expensive rank the mana covers instead of being skipped for a lower-level spell. A priest therefore keeps casting *Heal* at its affordable rank (party or self) rather than switching to *Lesser Heal* while any *Heal* rank is payable; *Lesser Heal* is only the fallback when no *Heal* rank is known or the cheapest known rank is unaffordable. Full ranks are used at or below critical health (`CriticalHealth`, 20% default). Some lines never downrank to fit a wound: heal-over-time spells, shields, area heals, and cooldown heals. In a fight, a heal over time or an absorb shield on a friendly target that the bot cannot pay at its highest rank is cast one rank lower; damage spells, buffs and cleanses are not.

### Healer Resting Order

Out of combat, when nobody is in combat and nobody is below the low-health line, a healing bot whose mana is under the drink start line (65%) sits down to drink to the stop line (`AlmostFullHealth` 90% with the item cheat, 85% otherwise) before topping up a member in the medium or almost-full band. While the bot is drinking or resuming a cut-short drink below that stop line, those top-ups and the priest's *Renew* top-up wait instead of standing the bot up; a danger heal (critical or low health) always fires immediately. A healer with no usable drink, or whose follow/meal gate refuses the drink, falls through to its heals instead of idling.

In a party led by a real player, a healer below 60% mana who is drinking finishes that drink (to 90% or the aura's end) while the player stays within 60 yd on the same map, nobody in the party fights and nobody is below 60% health; another mana user gets the same hold below 40% mana. A fight, a wounded member, the player walking past 60 yd or a new map ends the hold at once and the bot runs after the group; a rest-to-full order targets full mana, and a resumed drink within 5 seconds keeps the hold. The hold never starts a new drink on top of a running one. At 90% the hold ends without standing the bot up, so drink and food run to their end beside a standing player. An explicit follow, come, summon, attack or tank attack order from the player breaks the hold at once and holds off every drink and food for the next 20 seconds unless the bot has arrived within 10 yd, the player has stood still for 5 seconds and nobody fights; rest, drink, eat or stay clears that order at once. Bot-led runs and raids keep their own rest rules unchanged.

In a five-player dungeon you lead, healers and other bots following you can stop a meal to catch up between fights and wait until they are close again before starting another. See [when followers stop eating or drinking](../play/commands/party-actions.md#addon-action-buttons).

### Healer Positioning

When a party member is out of heal range or line of sight:
- The healer moves toward that member. The default follow anchor is the tank when nobody is injured.
- If another living healer already has that member in range and sight, the healer does not move unless the member is at or below critical health.
- Silenced, pacified, crowd-controlled, or out-of-mana (below 20%) healers do not count as covering a member.
- Out of combat, healers only move to members below 90% health.

</details>
