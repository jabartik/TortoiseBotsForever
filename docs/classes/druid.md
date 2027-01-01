---
id: classes-druid
title: Druid Bot Guide
category: classes
summary: Complete guide to Druid bot AI, shapeshifting forms, tanking, healing, DPS rotations, and the Forever class spell kit.
tags: [classes, druid, tank, healer, dps, hybrid]
relates_to:
  - classes-overview
---

# Druid Bot Guide

Druids fulfill Tank, Healer, Melee DPS, or Ranged Caster roles using flexible shapeshifting forms and hybrid spell kits.

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Feral (Bear)** | Tank | Dire Bear Form threat generation, mitigation, and taunts. |
| **Feral (Cat)** | Melee DPS | Cat Form stealth openers, combo point builders, and bleed finishers. |
| **Restoration** | Healer | Heal-over-time maintenance, direct burst heals, and emergency saves. |
| **Balance** | Ranged DPS | Nature and Arcane ranged nukes with Moonkin Form aura support. |

---

## What the bot does in combat

### Feral (Bear Tank)
- **Automatic pull-back:** With the default `pull back` strategy, when the tank starts a dungeon pull from range it walks the pack back to the group, so the fight happens at the party instead of at the pack. A `pullback` order uses the same return; it ends when the tank reaches the anchor or after `AiPlayerbot.PullBackMaxReturnTime` (15 seconds).
- Fights in Bear Form or Dire Bear Form, generating threat using *Swipe* and *Demoralizing Roar*; the roar also goes on a single elite or boss that lacks it, unless a warrior's *Demoralizing Shout* at least as strong is on it. Bears and cats keep *Faerie Fire* on their target without leaving the form.
- Stacks *Lacerate* to five and refreshes it near expiry (bleed plus high threat), and spends the rage dump on *Primal Bite* (high threat, 6 s cooldown) from 20 rage.
- Taunts loose mobs using *Growl* and *Challenging Roar*.
- Keeps *Maul* queued every swing from 15 rage instead of waiting for 40.
- Uses *Enrage* when healthy (at or above 70% health) and rage-starved (below 20 rage).
- Saves *Challenging Roar* for real emergencies: 3 or more loose mobs on non-tanks, not for a pack it already holds.
- Activates *Frenzied Regeneration* when health is low or critical, before any direct heal: the instant keeps its armor and rage, and *Regrowth*/*Healing Touch* follow only while it cannot run (on cooldown, no rage, not learned, or already active).

### Feral (Cat Melee DPS)
- Enters Cat Form and opens from stealth with *Ravage* from behind (the stronger opener), falling back to *Pounce* behind when Ravage is unavailable; *Pounce* may open from the front only where the core allows it. A prowl with no possible opener after two seconds falls back to the normal rotation from the front.
- Prowls out of combat as soon as a fight target is inside Prowl's range (30 yd; 20 yd when the mob already has a victim, 10 yd when it is also moving), shifting into Cat Form first when needed. An attack order holds the first auto-attack until the prowl lands, so the opener is not broken by a swing on the way in; with no fight target in range the prowl drops while the cat travels (a bot following its master keeps it while it stays within 10 yd). It never starts Prowl while a party member is in a fight.
- Walks round to the back while prowling instead of straight into the mob's face: it circles a few yards out until it is behind the target, then closes in and opens. A mob that already turns with the cat, or a run behind that takes longer than two seconds, is fought from the front as before.
- Builds combo points with *Claw*, *Rake*, and *Shred* and spends them on *Rip* and *Ferocious Bite*.
- Uses *Tiger's Fury* to boost damage and can use learned cat *Berserk* in hard fights, including [boss fights](overview.md#shared-bot-behaviors).
- On Forever, a Feral cat with the talent casts *Shifting Power* when its energy is 50 or less and its mana is at or above the low-mana threshold (15% by default): the conversion refills the energy bar, ranked below *Innervate* for a thirsty healer and above the *Faerie Fire* refresh. The row exists only in the Forever build. No trainer on this core teaches the spell and the automated `.tb train` pass did not apply it, so a pooled bot needs `.tb learn` before the row can fire.
- Drops threat with *Cower* at medium threat (60% or more) in party and raid encounters.
- Fires *Ferocious Bite* early on targets below 25% health with 1 or more combo points (against targets under 4000 health — bosses stay on Rip). The early execute bite ignores *Rip* and outranks it; the timed 5-combo-point bite fires only when *Rip* is absent (a bleed-immune target), because when *Rip* is missing and castable *Rip* is the better finisher and outranks it.
- Out of combat or in battlegrounds, prowling cats keep normal objective movement and routines.
- A prowling druid still ends a pull's join window on time.
- Off-heals wounded allies (*Regrowth*, *Healing Touch* by wound band) per [off-healing rules](overview.md#shared-bot-behaviors) (the `offheal` default kit, `AiPlayerbot.EnableOffSpecStrategies`).

### Restoration (Healer)
- Maintains *Rejuvenation* and *Regrowth* HoTs (Heal-over-Time spells) on injured allies.
- In level-60 raid combat, a non-tank above 85% health receives *Rejuvenation* only with an attacker or a periodic damage effect.
- Casts *Wild Growth* when two or more hurt members stand within 15 yards of the most wounded member: an instant group HoT on that member that also heals allies around it.
- In the low band (20–50%), casts *Regrowth* first and falls through to *Healing Touch* while Regrowth's heal-over-time is still running on the target, or when the druid has not learned Regrowth yet.
- In the medium band (50–70%, self and party), casts downranked *Healing Touch* first when incoming damage is slow or healer mana is low (falling back to *Regrowth*), and switches to *Regrowth* ahead of *Healing Touch* when incoming melee damage would push the target out of the band before *Healing Touch* lands (or into critical health).
- While that target still needs no direct heal, keeps *Rejuvenation* on it; idles by blanketing *Rejuvenation* on hurt allies missing it (outbidding grenades), and saves raid *Faerie Fire* for bosses while holding 80% mana.
- Casts direct heals (*Healing Touch*) downranked to match target wounds per [shared downranking rules](overview.md#shared-bot-behaviors). Heal-over-time spells do not downrank to fit the wound. In combat an unaffordable top rank can drop one rank.
- Chains *Nature's Swiftness* into an instant *Healing Touch* when allies suffer critical damage (held for that emergency, never popped on a quiet tick).
- Channels *Tranquility* only when the group is hurt together (never on two scratches).
- Supports party damage via the `+offdps` strategy per [healer off-DPS rules](overview.md#shared-bot-behaviors), staying in caster form to cast *Moonfire*, *Wrath*, and *Starfire* (the `offdps` default kit, `AiPlayerbot.EnableOffSpecStrategies`).

### Balance (Ranged DPS)
- Maintains *Moonkin Form* (when talented) and attacks from range with *Moonfire*, *Wrath*, *Starfire*, and *Insect Swarm*. *Starfire* is cast while *Eclipse* has stored a faster cast; otherwise *Wrath* is the filler.
- Casts *Hurricane* against packs of 3 or more clustered enemies, cancelling the channel when a mob under the party's crowd control stands in it (8 yards plus 2, or plus 5 for a sheep) or when no enemy that fights the group has stood in it for 1 second, looked at every half second. It is not started while an enemy the group is not fighting yet stands inside the blast plus 2 yards.
- When mana falls to 5% or less, walks into melee and auto-attacks in caster or Moonkin form (no Bear or Cat Form needed), saving regenerated mana; returns to ranged casting at 30% mana. A cast in progress finishes first. Turn it off with `co -oom melee` (`co +oom melee` to turn it back on).
- Honors [party threat back-off](overview.md#shared-bot-behaviors), pausing AoE spells if holding 50% or more of tank threat.
- Off-heals wounded allies (*Regrowth*, *Healing Touch* by wound band) per [off-healing rules](overview.md#shared-bot-behaviors) (the `offheal` default kit, `AiPlayerbot.EnableOffSpecStrategies`).

### Leveling (Below Level 10)
- Fights in melee using auto-attacks, keeping *Moonfire* applied (above 50% mana) and healing self with *Healing Touch* and *Rejuvenation*.
- Closes distance to enemies, using *Wrath* when immobilized.

<details>
<summary>Shapeshifting and form maintenance details</summary>

The bot maintains form based on assigned role:
- **Tank:** Stays in Bear Form or Dire Bear Form.
- **Melee DPS:** Stays in Cat Form.
- **Ranged DPS:** Stays in Moonkin Form (if talented) or Humanoid form.
- **Healer:** Stays in Humanoid Form.

Movement slows like daze or chill do not break form. Physical roots break form only when the combat target is out of melee reach or line of sight, allowing tanks to hold aggro without wasting mana.
- A cat or bear leaves its form for a heal only when its mana covers the heal and the form spell back; under 20% health with no other healer in the group it still shifts out.

</details>

---

## Custom abilities

- **Swiftmend:** consumes a running *Rejuvenation* or *Regrowth* heal-over-time for an instant heal, and only casts when one is running.
- **Lacerate:** the bear's stacking bleed (five stacks, 15 s) and steady threat; refreshed only near expiry.
- **Primal Bite:** the bear's high-threat rage dump on a 6 s cooldown, from 20 rage.
- **Wild Growth:** an instant group heal-over-time on a 6 s cooldown, aimed at the most wounded member and reaching allies within 15 yards of that member.
- **Tree of Life Form:** not on ForeverCore; no class can learn it there, so the form row is compiled out of the Forever build and the Restoration druid heals from caster form.
- **Savage Bite:** Not on ForeverCore yet; *Primal Bite* is the bear's rage dump on this data.

---

## Utility & interrupts

- **Crowd Control:** Casts *Entangling Roots* to peel a melee attacker that is hitting the druid itself; a mob on the tank (or anyone else) is never rooted to kite it. Casts *Hibernate* on assigned CC marks and, with `auto cc` on (the default for a real player's party), on one beast or dragonkin of the pack (casters first): a loose one, in a pack of three or more also one on the tank that nobody means to kill now ([rules](../play/commands/party-actions.md)); *Entangling Roots* is used on an assigned or loose CC target only. A healer druid leaves the add to a damage-dealing party bot (never the tank) whose automatic crowd control fits the creature.
- **Interrupts & Stuns:** A bear stops a cast with *Bash* when no kick of the party can stop it: the cast of its own target, or another enemy's cast at a party member (the healer or the tank), with that enemy within melee reach. It never bashes an enemy that is not in combat yet (the stun would open the pull), a boss or a stun-immune enemy, and one bot stops one cast. While a mana user that is no boss is among the attackers and *Bash* is ready, *Maul*, *Lacerate* and *Primal Bite* leave its 10 rage behind (a five-stack *Lacerate* about to fall off is still refreshed). This works whatever [`AiPlayerbot.InterruptAllowStun`](../server/settings/combat.md#aiplayerbotinterruptallowstun) says. Uses *Feral Charge* to gap-close on distant targets.
- **Combat Resurrection:** Casts *Rebirth* on dead party members during combat.
- **Out-of-Combat Resurrection:** Casts *Revive* (learned at level 12) on dead party members and keeps *Rebirth* for combat.
  A druid without *Revive* uses *Rebirth*, but saves it if a living priest, paladin, shaman or druid near the body can revive that ally.
  Players and bots count if they know at least one rank of their resurrection spell.
  Explicit revive orders bypass this check for a druid without *Revive*.
- **Innervate:** Casts *Innervate* on the lowest-mana healer of the group below `AiPlayerbot.InnervateManaThreshold` (25% default, must still be below it even when manually boosted), herself included, a player who heals too, and shifts to caster form first. With no healer that low another mana user gets it. A member under `AiPlayerbot.CriticalHealth`, out of range or out of sight is passed over. Feral cats will shift out to feed an empty healer. The [party threat back-off](overview.md#party-threat-back-off) never holds it.
- **Barkskin:** Casts *Barkskin* at medium health (50–70%) in Balance, Restoration and Feral (Bear) specs; Feral cats skip it.
- **Party Buffs:** During a safe pause, affordable *Mark of the Wild* or *Gift of the Wild* goes out before *Thorns* and a new drink. The druid gives *Thorns* to tanks first. Multiple druids coordinate buff claims to prevent duplicate casts.
- **Solo Survival:** Solo druids level 10+ with mana at or above the low-mana line stand their ground and self-heal rather than fleeing when outnumbered.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever druids on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Balance / Feral / Restoration) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Balance** | Ranged DPS | `38 / 0 / 13` | Moonkin Form (level 40), Eclipse, Vengeance, Insect Swarm, Genesis, Dreamstate, Improved Starfire. |
| **Feral (Cat)** | Melee DPS | `9 / 32 / 10` | Predatory Discipline, Shifting Power, Blood Frenzy 2/2, Feral Instinct, Leader of the Pack, Lacerate, Primal Bite, Rend and Tear, Heart of the Wild. |
| **Feral (Bear)** | Tank | `9 / 32 / 10` | Thick Hide, Feral Instinct, Blood Frenzy 1/2, Leader of the Pack, Lacerate, Primal Bite, Rend and Tear, Heart of the Wild; none of the cat's Predatory Discipline or Shifting Power. |
| **Restoration** | Healer | `13 / 0 / 38` | Swiftmend (level 29), Wild Growth (level 40), Nature's Swiftness, Bloom, Gift of Nature. |

The client rework of 25 November 2026 changed the Balance tree: *Improved Starfire* has 2 ranks and *Dreamstate* stands where *Moonfury* was. The Balance build keeps its other picks and puts the 3 points that freed into *Genesis*; this has not been measured on a training dummy yet.

The bear build is Wowhead's Forever dungeon and raid "Mono Bear" (updated 2026-12-02): the census above has no separate bear spec, and its feral picks are mostly cats. The bear spends its points in that guide's levelling order with the bear's talents in place of the cat's, so a level 22 bear already has Thick Hide.

A feral druid plays Bear only when it holds the tank role (`.bot role <bot> tank` or `bear`, `.tb role` or `.bot lfg`); otherwise it fights as Cat DPS.

Which tree and build it spends its talent points on:
- Its own role is the role it was hired with or given with `.bot role <bot> tank` or `bear`, or `.tb role <bot> tank`. A role it holds only for a while never counts: a dungeon run's tank or dps, the dungeon finder's or a group fill's role, or the stand-in tank of a party without one. When such a hold ends, the bot goes back to its own role, so the way it fights and its talents agree again.
- The points it already spent decide first. A rank that only one build takes counts for it: Thick Hide for the bear; Predatory Discipline, Shifting Power or a second Blood Frenzy rank for the cat. The build with more such ranks is kept, so a role change never adds the other build's talents. Ranks both builds take (Ferocity, Feral Swiftness, Feral Instinct and the rest a cat holds below level 29) decide nothing.
- When its points do not tell (none spent yet, or only shared talents), its own role picks: a tank druid takes the Feral tree and the bear build, a healer the Restoration tree; a druid with no own role takes the tree and build its points or its roll give.
- `.bot talents <bot> reset` re-spends by its own role: a cat ordered tank becomes a whole bear, a bear ordered `cat` or `dps` a whole cat. Without an own role (after a restart) the reset keeps the build its old points were.
- A druid already levelled as a cat (level 29 and up) that you make a tank keeps the cat build until that reset.
- The role is not kept through a server restart. A druid that already has Thick Hide stays a bear. A bear below level 17 has only talents both builds take, so after a restart it needs `.bot role <bot> tank` again before its next level-up, or it goes on as a cat.
---

## Class settings

There are no class-specific combat-behavior flags for Druids. General combat, healing, and resting thresholds are configured in [Combat settings](../server/settings/combat.md).
