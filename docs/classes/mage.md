---
id: classes-mage
title: Mage Bot Guide
category: classes
summary: Complete guide to Mage bot AI, elemental rotations, Polymorph CC, Counterspell interrupts, conjured refreshments, and Arcane Power safety.
tags: [classes, mage, dps, ranged, cc]
relates_to:
  - classes-overview
---

# Mage Bot Guide

Mages provide high-burst ranged spell DPS, dependable crowd control (*Polymorph*), school-locking interrupts (*Counterspell*), and party refreshments.

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Frost** | Ranged DPS | Crowd control, survivability, and shattered critical strikes. |
| **Fire** | Ranged DPS | Massive spell burst, periodic Ignite burns, and instant Pyroblasts. |
| **Arcane** | Ranged DPS | High single-target burst, mana efficiency, and instant Presence of Mind casts. |

---

## What the bot does in combat

On a slope, a mage stays put if the enemy is in range and the spell has a clear line of sight. It checks that same sight line when choosing where to approach or retreat.

Outside bot-led runs, a mage grouped with a player in a dungeon or raid skips *Blink* when the spell would land more than 5 yards above or below the mage or when the floor cannot be read. It checks the intended direction, away from the attacker for *Blink Back*, using the spell's distance and where walls stop it. This check is skipped while floating, falling or swimming.

With `TortoiseBots.Player.KeepClearOfIdle = 1` (the default), mages in a five-player dungeon you lead skip their own
*Blink* and *Blink Back* if the path or landing would wake a sleeping group.
The check uses the spell's actual landing, including when a wall stops *Blink Back* early.
A direct *Blink Back* order bypasses this idle-enemy check and its two-second pause.

### Frost Mage
- Defaults to *Frostbolt* in combat; pulls open with Shoot (wand).
- If enemies close within 8 yards and attack the mage, turns away and casts *Blink* to reset distance. With `.bot behavior <bot> noblink on` it never casts *Blink* inside a dungeon or raid and keeps fighting instead. In a dungeon run with `TortoiseBots.Run.BlinkIdleGuard = 1`, it skips *Blink* when the landing point is within an idle pack's pull-aggro clearance (it may still walk). In a bot-led dungeon run with `TortoiseBots.Run.HoldClearOfIdle = 1`, it skips the blink back for 2 s when its straight way or landing would wake a sleeping pack. With `TortoiseBots.Run.BlinkMindsLanding = 1` (the default) a bot-led dungeon run's mage works out the landing point first and turns or does not *Blink* when it lies over the step's ledge line, by a pack nobody has pulled, behind a shut door or over a drop.
- Casts *Ice Lance* on a frozen target or a Fingers of Frost proc; instant, on its own 8-second cooldown, so it never replaces the Frostbolt filler.
- Roots attackers with *Frost Nova* — only when a mob within reach is attacking the mage itself, skipping targets already frozen or immune.
- Casts *Arcane Explosion* when 3 or more enemies cluster inside 10 yards and none of them is loose on the party.
- Casts *Flamestrike* on 3 or more grouped enemies, layering channeled *Blizzard* over the burning zone (6-second window); *Blizzard* is not started while a mob under the party's crowd control stands in its area (the 8-yard blast plus 2 yards, 5 yards for a sheep, which wanders), and the running channel is looked at every half second with the same reach: it stops when a crowd-controlled mob comes inside it, or when fewer than two enemies it can damage have been fighting the group inside the blast for 1 second. A new idle creature walking into the blast does not stop it. Area spells are also not cast while an enemy the group is not fighting yet (hostile or neutral, awake) stands inside the blast plus 2 yards, so a *Blizzard* does not pull a pack nobody wanted; a player's direct `cast` order is carried out, and enemies immune to the spell or its school do not count towards the "3 or more enemies" rows. Every rank may be cast at a hostile target (the cast gate used to refuse it as a friendly spell). While *Blizzard* runs over enough enemies, the mage's own mana recovery (Evocation, mana gem, mana potion) and a new *Blizzard* wait; a player's order, *Frost Nova*, *Blink*, *Ice Block* and low-health potions still go.
- In party fights against ordinary enemies, *Flamestrike* and *Blizzard* come before filler once at least three enemies in the blast are [held by the party](overview.md#shared-bot-behaviors) and the mage can afford the cast.
- The mage can move the blast away from a controlled enemy and still hit three. An enemy outside the fight can still stop the cast.
- A Frost mage's *Flamestrike* and any mage's *Blizzard* wait through the first 10 seconds of a fresh fight,
  even when the tank already holds the pack.
- Without a living tank present, mages use the usual area spell rules, including the opener wait.
- The 10 seconds run on one clock per fight: it starts at the first engage and is not restarted by pull orders or by re-entering combat inside the same fight (a break of 5 seconds or more out of combat starts a new fight). A Frost mage casts *Blizzard* before *Flamestrike* on a pack of 5 or more enemies; on 3 or 4 the order is unchanged.
- Weaves *Cone of Cold* against 2 or more enemies at ranged scan, cast only inside 10 yards while facing the target.
- Activates *Cold Snap* when any Frost cooldown (*Frost Nova*, *Cone of Cold*, *Ice Barrier*, *Ice Block*, *Frost Ward*) is spent.
- Area spells (*Blizzard*, *Flamestrike*, *Cone of Cold*) respect the 50% [party threat back-off](overview.md#shared-bot-behaviors).
- Against a target that takes extra damage from another school it still casts *Frostbolt*: the Frostbolt combat row fires whenever the spell can be cast and outranks the situational filler, so a frost mage rarely switches school — only a target immune to frost lets the filler cast another school's nuke.

### Fire Mage
- Casts *Fireball* as primary filler and weaves *Scorch* to maintain Fire Vulnerability when it has the Improved Scorch talent (refreshing when 7 seconds or less remain).
- Uses *Combustion* in hard fights or against [healthy bosses](overview.md#shared-bot-behaviors).
- On Forever, critical strikes with *Fireball*, *Frostfire Bolt*, *Fire Blast* and *Scorch* stack *Heating Up* on the mage (up to the client's 3 stacks, 20 seconds). Each stack shortens the next *Pyroblast*'s cast time; the bot spends the proc at the last stack, and also spends a partial stack in the last 3 seconds before the aura expires rather than let it go unused. The Turtle *Hot Streak* row is not on Forever: its proc ids are absent from the client.
- Consumes a *Missile Barrage* proc (talent) with a free, faster *Arcane Missiles* channel before the next *Fireball*, and waits only for the shortened channel.
- Consumes *Presence of Mind* with instant *Pyroblast*.
- Never starts a full-length *Pyroblast* only to renew its burn: without *Heating Up* or *Presence of Mind*, *Fireball* does more in the same time.
- Uses *Fire Blast* on cooldown in PvE and raids (instant, above the Fireball filler) and as a finishing blow below 20% target health.
- Uses *Blast Wave* on enemies that reach it inside 10 yards, but holds it while a sheeped or sapped mob, a mob marked for crowd control (whichever party member was ordered to control it, even before its pack is pulled and it joins the fight, hostile or still neutral), or a mob ordered ignored with `.tb ignore` stands inside the same 10-yard burst, so the pack's crowd control is not shattered and the ignored mob is left alone.
- Casts *Arcane Explosion* when 3 or more enemies cluster inside 10 yards and none of them is loose on the party.
- Automatically falls back to *Frostbolt* when facing fire-immune enemies with the [spell-school switch](../../forever/docs/TB-COMMANDS.md#spell-school-switch-read-out-48) on: the Fireball row cannot land, so the filler casts the switch's pick (*Frostbolt*) in its own turn. With the key at its default 0 the template-immunity gate only vetoes *Fireball*, and the bot waits.
- With the spell-school switch on, against a target that takes enough extra damage from *Frostbolt* it alternates *Fireball* (the debuff row, while the burn is missing) and *Frostbolt* (the filler, while the burn ticks), so a live vulnerability is used whenever the burn does not need refreshing.

### Arcane Mage
- Casts *Arcane Blast* as the primary filler (short cast, 15% base mana, and its cost climbs with each stack of its own buff); falls back to *Arcane Missiles* while the blast is not learned yet or out of mana reach.
- Consumes a *Missile Barrage* proc with a shorter, cheaper *Arcane Missiles* channel before the next blast.
- Casts *Heating Up*'s *Pyroblast* at the proc's last stack, or with a partial stack just before it expires (the Arcane preset takes the same fire talent).
- Casts *Arcane Barrage* when the build has the talent. The current Arcane preset does not buy it, so the row stays quiet until it does; the spell is instant and can trigger *Missile Barrage*.
- Spends *Arcane Wrath* whenever its 6-second cooldown is ready; the nuke scales with maximum mana.
- Uses *Fire Blast* on cooldown in PvE and raids (instant, between *Arcane Wrath* and *Arcane Blast*).
- Uses *Presence of Mind* for instant burst spells.
- Casts *Arcane Explosion* at point-blank range when enemies close in. The shared area-spell safety rules still apply.

<details>
<summary>Wand and mana recovery details</summary>

- When the primary filler is out of mana reach, the bot fires cheaper *Frostbolt* before falling back to the wand.
- Below `AiPlayerbot.LowMana` (default 15 %), the wand is the main damage: mana-costing damage spells yield to *Shoot*, while heals, shields, *Polymorph* and other emergencies stay available.
- Solo, a mob within three wand hits of death is finished with the wand instead of another nuke.
- Wand swings stand down as soon as filler spells are affordable again, or when a *Polymorph* target is queued for crowd control.

</details>

---

## Custom abilities

- **Arcane Power:** The bot enforces a 70% mana floor and requires a live hostile target before activating, and never cancels the buff once active.
- **Evocation:** Arms below 40% mana, channels when out of spell reach, and cancels at 95% mana. If an enemy is
  attacking the mage, the bot can use a mana potion under the [combat mana rules](overview.md#combat-mana-recovery).
- **Arcane Rupture:** Not on ForeverCore yet.
- **Icicles:** Not on ForeverCore yet.
- **Hot Streak:** Not on ForeverCore yet; Forever's version of the proc is *Heating Up* above.

---

## Utility & interrupts

- **Polymorph CC:** Casts *Polymorph* on assigned CC marks and, with `auto cc` on (the default for a real player's party in the open world and 5-man dungeons), on one beast or humanoid of the pack (casters first, never a critter): a loose one, in a pack of three or more also one on the tank that nobody means to kill now ([rules](../play/commands/party-actions.md)). The party's bots leave that mob alone from the pick on. A healer bot leaves the add to another non-tank party bot whose automatic crowd control fits the creature. Damage dealers leave a sheeped mob for the tank's target or the next valid one. Stands still during casting and prevents AoE spells near sheeped mobs.
- **Interrupts:** Casts *Counterspell* immediately upon detecting dangerous enemy spell casts, locking the school.
- **Food & Drink Conjuration:** Conjures food and water out of combat for itself when it has none. You can also order conjuration with `.bot service <Name> conjure <food|water>` and trade it through the addon.
- **Portals:** `.bot service <Name>` lists the portals the mage knows, and `.bot service <Name> portal <spellId>` casts one (the addon's service action does the same). Out of combat only, rune is free. Only the mage's group can use the portal, so invite the bot first.
- **Portal Follow:** When you step through a party mage's city portal, your bots follow on their own: each walks to the portal and uses it, out of combat and with the follow strategy, and a mage bot that cast it goes last (at least five seconds). If the portal closes first, or forty-five seconds pass, the bot asks for the summon to you instead.
- **Mana Gems & Runes:** Uses the strongest mana gem held (Ruby down to Agate) below 40% mana and makes more between
  pulls. A [Dark Rune](overview.md#combat-mana-recovery) is an option when no ready gem is held.
- **Party Buffs:** During a safe pause, affordable *Arcane Intellect* or *Arcane Brilliance* goes to party members who use mana before the mage starts a drink. Mages refresh expiring buffs and coordinate claims to avoid duplicate casts.
- **Defensive Wards:** Casts *Mana Shield* at low health (also requires mana above medium) and *Ice Block* at critical health.
- **Decurse:** Casts *Remove Lesser Curse* on party members afflicted by debilitating curses.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever mages on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Arcane / Fire / Frost) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Arcane** | Ranged DPS | `32 / 16 / 3` | Arcane Power, Presence of Mind, Arcane Blast, Missile Barrage, Arcane Instability. |
| **Fire** | Ranged DPS | `15 / 33 / 3` | Combustion, Pyroblast, Ignite, Fire Power, Critical Mass. |
| **Frost** | Ranged DPS | `10 / 0 / 41` | Ice Barrier, Ice Block, Shatter, Cold Snap, Winter's Chill. |

---

## Class settings

The dungeon-run *Blink* settings above are in [Dungeon and raid settings](../server/settings/dungeons-raids.md). General combat and mana thresholds are in [Combat settings](../server/settings/combat.md).
