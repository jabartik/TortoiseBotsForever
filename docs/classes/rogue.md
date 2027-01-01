---
id: classes-rogue
title: Rogue Bot Guide
category: classes
summary: Complete guide to Rogue bot AI, stealth openers, combo point spenders, poison application, interrupts, and dungeon threat drops.
tags: [classes, rogue, dps, melee, stealth]
relates_to:
  - classes-overview
---

# Rogue Bot Guide

Rogues deliver exceptional single-target physical melee DPS, pre-combat crowd control (*Sap*), rapid interrupts (*Kick*), and defensive threat dumps (*Feint*, *Vanish*).

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Combat** | Melee DPS | Sustained sword/mace DPS, Slice and Dice uptime, and Blade Flurry cleave. |
| **Assassination** | Melee DPS | Dagger strikes, poison synergy, Cold Blood burst, and high critical damage. |
| **Subtlety** | Melee DPS | High mobility, bleed scaling, Preparation resets, and opening burst. |

---

## What the bot does in combat

- A rogue assigned to tank can pull with a bow, gun, crossbow, or thrown weapon when the matching attack, weapon skill, and ammunition are available. Otherwise the rogue closes for melee.

### Stealth & Openers
- Automatically enters *Stealth* out of combat when a nearby target is present and Stealth is ready, never while the party fights. A rogue that stealthed on its own and is still stealthed when the party is attacked opens or leaves *Stealth* within 3 seconds; one you ordered into *Stealth* stays.
- Manoeuvres behind targets to open with *Ambush* (with main-hand daggers) or *Garrote* (bleed, no weapon requirement).
- Uses *Cheap Shot* as a fallback opener or when lockdown stuns are required.
- An attack order gives the rogue up to three seconds to land a stealth opener before it starts fighting in the open.
- If the route behind the enemy ends outside melee reach, the rogue tries a direct approach and keeps its swing ready as it closes.
- A reachable enemy stays selected when it cannot path to its own target. Enemies that are evading are dropped.
- At level 60 in PvE, Subtlety uses learned *Premeditation* in stealth and prefers *Garrote* from behind, reapplying its own bleed after it expires if the spell can be cast.
- When *Stealth* ends, the rogue resumes its usual actions in and out of combat, even if automatic *Stealth* is off.
- **Pre-pull Sap:** When assigned a crowd control mark on an unpulled humanoid, a rogue with a live-client master stealths forward and casts *Sap* before combat begins. With the setting on (off by default), the approach keeps clear of the other mobs in the pack and is skipped when no safe route exists ([`AiPlayerbot.SapApproachAvoidPack`](../server/settings/class-behaviour.md#aiplayerbotsapapproachavoidpack)).
- In bot-led dungeons with `TortoiseBots.Run.OwnStepsShutDoors` on, a refused walk to a Sap waypoint or the final spot makes the rogue skip that target for 30 seconds.
- A stealthed rogue still ends a pull's join window on time.

### Combo Points & Finisher Priority
- Combat builds with *Sinister Strike*. Assassination uses *Mutilate* from level 40 and falls back to *Backstab* or *Sinister Strike*.
- Subtlety uses *Ghostly Strike* whenever it can cast it, then favors *Hemorrhage* from any side.
- If *Hemorrhage*, *Sinister Strike*, or *Ghostly Strike* keeps failing for three seconds while normal swings land, the rogue tries a safe spot on the target's level. It tries at most once every five seconds and respects dungeon stands and ledges.
- Until it learns *Hemorrhage*, Subtlety saves energy for *Backstab* when it knows the spell and is behind its target with a main-hand dagger.
- Combat puts *Slice and Dice* before *Eviscerate*. Assassination puts *Eviscerate* first.
- Subtlety uses *Slice and Dice* at one to three combo points and above 40% target health. At level 60 in PvE it can also refresh with less than two seconds left or when the new buff would last at least three seconds longer than the previous full duration.
- Combat and Assassination use *Eviscerate* from four points and *Rupture* from four and three points respectively.
- Subtlety uses *Rupture* from four points if its bleed is missing and the target is expected to live at least eight seconds.
- Subtlety normally uses *Eviscerate* at five points. Rogues can spend any banked points on it at 25% target health or below.
- *Expose Armor* is withheld if the target already carries *Sunder Armor*.

### Cooldowns & Defensive Play
- **Combat:** Activates *Adrenaline Rush* and *Blade Flurry* whenever ready in combat. *Blade Flurry* is automatically cancelled if a crowd-controlled mob comes within 8 yards.
- **Assassination:** Holds *Cold Blood* until 4 or more combo points are banked to guarantee a critical finisher strike.
- **Subtlety:** Activates *Preparation* when a resettable cooldown (Evasion, Sprint, Vanish line) is spent.
- **Defensives:** Triggers *Evasion* at low health, *Blind* to peel attackers, and *Vanish* at critical health (below 20%) to drop threat. *Blind* fires ahead of *Vanish*. *Feint* is cast only when a living party tank or pet is present to hold aggro.

<details>
<summary>Dungeon threat drops in detail</summary>

When enabled via configuration, rogues in 5-man dungeons use the same threat-drop discipline as in raids (5-man means a dungeon map that is not a raid):
- Casts *Feint* upon reaching medium threat (relative threat at or above 60%).
- Casts *Vanish* upon reaching high threat (relative threat climbing past 80%), provided the tank is holding the target.
- Requires an active, living tank to prevent accidental resets in solo play.

</details>

---

## Custom abilities

- **Death Mark** comes before the regular *Eviscerate* at five points against targets above 30% health.
  The stored damage lands six seconds later.
- **Shank:** Forever's off-hand strike restores energy and can trigger the Venom and Boot Knife talents. Its energy gain earns it a place in the rotation even with low damage. It is used in melee combat out of stealth at 5–80 energy (5–65 with Flash of Steel). Set [`TortoiseBots.Run.RogueShank`](../server/configuration.md) to 0 to disable it.
- **Mutilate:** Forever's Assassination builder, learned from the class line and the trainer at 40; it replaces Backstab, which stays as the fallback.
- **Surprise Attack, Noxious Assault, Envenom, Shadow of Death and Mark for Death:** Not on ForeverCore yet.

---

## Utility & interrupts

- **Poisons:** At level 60 in PvE, rogues prefer Instant Poison on the main hand and Deadly Poison on the off hand,
  or use one available kind on both hands. They wait for any poison or stone to expire, then follow the
  [saved poison choice](../play/commands/bot-panel.md#choices) for that hand or use the defaults. Below level 60,
  the PvE poison strategy uses Instant on both hands and the raid strategy prefers Deadly off hand.
  The PvP poison strategy uses Crippling off hand.
  - At any level, a pool rogue with free materials uses the highest usable rank for each hand. It makes one dose when
    needed, and that dose cannot be sold, mailed or auctioned. At level 60 in PvE, other rogues use the stock in their bags.
  - Pool rogues with free materials retry after 60 seconds if their bags are full. They reapply outside combat after the
    existing coating expires.
  - A pool rogue can apply poison while a ranged auto-attack is still selected after combat, once its casts and channels finish.
- **Interrupts:** Casts *Kick* immediately to lock out enemy spell casts. Uses *Kidney Shot* as a stun fallback. With `AiPlayerbot.InterruptIgnoresThreat = 1` (off by default) *Kick* also goes out while the rogue is over the threat back-off line, which otherwise holds it, as long as the Kick would not pull the caster off the tank (under 110 % of the tank's threat on it).
- **Self-Defense CC:** Uses *Gouge* at medium health (50–70%) and *Blind* at critical health (below 20%) to disorient attackers. *Gouge* only works while the target faces the rogue; with `AiPlayerbot.SpellFacingPrecheck = 1` (off by default) a rogue behind its target skips it instead of trying it over and over. *Sap* is a pre-pull CC on an assigned mark (or a marked humanoid out of combat); the automatic `auto cc` pick does not use it because the rogue and target must be out of combat.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever rogues on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Assassination / Combat / Subtlety) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Combat** | Melee DPS | `16 / 35 / 0` | Adrenaline Rush, Blade Flurry, Hack and Slash, Flash of Steel, Weapon Expertise. |
| **Assassination** | Melee DPS | `37 / 13 / 1` | Cold Blood, Seal Fate, Mutilate, Vile Poisons, Improved Poisons. |
| **Subtlety** | Melee DPS | `13 / 7 / 31` | Hemorrhage, Preparation, Premeditation and Death Mark. Improved Slice and Dice (2), Boot Knife (2) and Death Mark (1) replace Improved Gouge (3) and Lethality (2). |

---

## Class settings

- [`AiPlayerbot.RogueDungeonThreatDrops`](../server/settings/class-behaviour.md#aiplayerbotroguedungeonthreatdrops): Enables Feint on medium threat and Vanish on high threat in 5-man dungeons. On by default.
- [`AiPlayerbot.SapApproachAvoidPack`](../server/settings/class-behaviour.md#aiplayerbotsapapproachavoidpack): The pre-pull Sap approach goes round the pack, or the Sap is skipped when no safe route exists. Off by default.
- [`TortoiseBots.Run.RogueShank`](../server/configuration.md): Adds Shank to the rogue rotation at 5-80 energy with an off-hand weapon. On by default; set it to 0 to turn it off; read on every check, so `.reload config` applies it.
