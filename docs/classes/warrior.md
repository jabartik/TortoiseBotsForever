---
id: classes-warrior
title: Warrior Bot Guide
category: classes
summary: Complete guide to Warrior bot AI, stance dancing, tanking rotations, melee DPS, shouts, and class abilities.
tags: [classes, warrior, tank, dps, melee]
relates_to:
  - classes-overview
---

# Warrior Bot Guide

Warriors serve as primary dungeon tanks or powerful melee DPS, managing dynamic stance switches, rage expenditure, interrupt timing, and defensive cooldowns.

## Specs & roles

| Spec | Role | Primary Focus |
| :--- | :--- | :--- |
| **Protection** | Tank | Defensive Stance holding, Sunder Armor stacking, Shield Slam, and peel taunts. |
| **Arms** | Melee DPS | Battle Stance two-handed strikes, Mortal Strike, Overpower procs, and cleaves. |
| **Fury** | Melee DPS | Berserker Stance dual-wielding, Bloodthirst, Whirlwind, and Execute bursts. |

---

## What the bot does in combat

### Protection (Tank)
- **Pull & Engagement:** With [`AiPlayerbot.WarriorGapCloser`](../server/settings/class-behaviour.md#aiplayerbotwarriorgapcloser) on (off by default), out of combat, with a target 8-25 yards away, swaps to Battle Stance and opens with *Charge*, then swaps back to Defensive Stance. A mob already hitting a party member (a pack a rogue or healer pulled) is charged first; a crowd-controlled mob never is. In a dungeon an unengaged pack is only charged on a melee pull or attack order.
- **Ranged pull:** A warrior with the matching attack, weapon skill, and ammunition shoots with a bow, gun, crossbow, or thrown weapon. Without a usable shot the warrior closes for melee. A warrior alone fights as soon as the shot lands. Known problem: in a dungeon run the tank often walks when he should shoot, and then pulls with his body (#1319).
- **Automatic pull-back:** With the default `pull back` strategy, when the tank starts a dungeon pull from range it walks the pack back to the group, so the fight happens at the party instead of at the pack. A `pullback` order uses the same return; it ends when the tank reaches the anchor or after `AiPlayerbot.PullBackMaxReturnTime` (15 seconds).
- **Healer Rescue:** In combat, a mob hitting the healer or another non-tank member 8-25 yards away gets *Intercept* (a Berserker Stance swap and back) when the rage left after the swap pays for it; otherwise the tank runs in and taunts.
- In a player-led dungeon emergency, a warrior holding the boss skips *Charge* and *Intercept* and can taunt in place.
- **Threat Generation:**
  - Maintains *Shield Block* on cooldown, which opens up *Revenge*. While something hits the tank in melee and it is under 80% health, or two or more do, the block goes before *Sunder Armor* and *Shield Slam* (five-player parties only; raids, battlegrounds and solo bots keep the old order).
  - Uses *Revenge* as soon as a block, dodge or parry opens it, before *Sunder Armor* and *Shield Slam*.
  - Stacks *Sunder Armor* to 5 stacks, refreshing before expiry. With [`AiPlayerbot.AnnounceSunderStacks`](../server/settings/class-behaviour.md#aiplayerbotannouncesunderstacks) on (off by default), says "5 Sunders on <target>" once per elite or boss target when a real player is in the group; damage-dealing warriors do the same.
  - Casts *Shield Slam* on cooldown (or when procced by Improved Shield Slam).
  - Uses *Thunder Clap* against 2 or more melee attackers, again once the target lost it. With 3 or more enemies within its 8 yards it is cast whenever it is ready and paid; those extra casts are held back when an idle enemy stands in the blast. They happen in five-player parties only (not in raids, battlegrounds or solo), and beside a second tank only for the tank whom most of those enemies attack. On Forever the spell needs Battle or Defensive Stance; the tank stays in Defensive, so it can cast it.
  - Opens with *Shield Slam* when it is ready and treats *Sunder Armor* as the filler while the stack builds.
  - On Forever, presses *Victory Rush* whenever a killing blow opens its window: a free hit that also heals the warrior and builds threat, above the plain rotation while *Shield Block* and *Revenge* keep their higher band. The core grants the window aura (402975) on the killing blow, so the row fires inside it; bots learn the spell at level 20 with the rest of the class trainer's list. The row exists only in the Forever build.
- **Mitigation & Taunts:**
  - Uses *Last Stand* (3 min cooldown) at low health (20–50%) and keeps *Shield Wall* (15 min) for critical health (below 20%); a tank without *Last Stand* uses *Shield Wall* at low health too. At critical health *Last Stand* covers when *Shield Wall* cannot be cast, and the second never follows within 5 seconds of the first. Both health lines are the `CriticalHealth` (20) and `LowHealth` (50) defaults.
  - At level 60 in raids, an estimated boss swing that would put the tank below critical health can bring those cooldowns forward.
  - Taunts with *Taunt* immediately if any attacker peels onto non-tank party members.
  - Intervenes to intercept attacks aimed at focused group members.
  - During an emergency in a player-led dungeon, tries Intervene or Charge when in range and walks toward the chosen enemy in the same turn if neither spell can be used.
  - Falls back to *Mocking Blow* (from Battle Stance, back to Defensive after) when *Taunt* is on cooldown and the mob left the tank; it swaps stance for it only with [`AiPlayerbot.WarriorTankKeptRage`](../server/settings/class-behaviour.md#aiplayerbotwarriortankkeptrage) on (off by default).
  - Saves *Challenging Shout* for real emergencies: 3 or more loose mobs on non-tanks, not for a pack it already holds.
  - Casts *Battle Shout* on itself for threat when 3 or more enemies are within 10 yards, in combat, with 40 or more rage and not more often than every 10 seconds; *Shield Slam*, *Revenge*, *Thunder Clap* and *Taunt* come first.
- **Buffs:** Keeps *Battle Shout* on the party like the other specs, under the same *Blessing of Might* and 10-rage checks, and applies a sharpening or weight stone to its weapons between fights. It adds *Demoralizing Shout* on top.

### Arms & Fury (Melee DPS)
- *Death Wish* and *Recklessness* can fire in hard fights or against [healthy bosses](overview.md#shared-bot-behaviors).
  When both share a cooldown, *Death Wish* (more damage) is used first and *Recklessness* waits while *Death Wish* is known; *Death Wish* is skipped for the tank and while a group healer is low on mana.
  The extra chance to use *Recklessness* against a boss is for damage dealers.
- **Opening (both specs):** With `AiPlayerbot.WarriorGapCloser` on (off by default), out of combat and with the target 8-25 yards away, opens with *Charge* (Fury swaps to Battle Stance for it and back to Berserker Stance after); a crowd-controlled mob is never charged, and in a dungeon only a mob already in the fight is.
- **Arms:**
  - Fights in Battle Stance, maintaining *Rend*, casting *Mortal Strike* on cooldown and *Overpower* on dodges. It swaps to Berserker Stance for *Pummel* and *Intercept*, then back to Battle Stance, but never dances for anything else — and never casts *Thunder Clap* in a group (a tank-only spell; solo Arms keeps it).
  - Casts *Slam* between *Mortal Strikes* when it stands still and the target is at 20% health or more, never when the cast would delay *Mortal Strike*; once *Mortal Strike* is known, only from 45 rage, so the strike's 30 stays.
  - Casts *Spearing Strike* when its build has the talent (a Forever Arms talent: 15 rage, 20 s cooldown, 75% weapon damage with a bonus against giants, dragonkin and mounted targets) between *Mortal Strike* and *Heroic Strike*; it only fires from Battle Stance.
  - On Forever, presses *Victory Rush* whenever a killing blow opens its window: a free hit that also heals the warrior, above the normal rotation and below *Execute*. Fury presses it the same way (its execute row sits lower, so the free hit wins while the window is open). The core grants the window aura (402975) on the killing blow, so the row fires inside it; bots learn the spell at level 20 with the rest of the class trainer's list. The row exists only in the Forever build.
  - Cleaves packs with *Sweeping Strikes* (Battle Stance, 3 or more attackers in melee) and *Whirlwind* (only while already in Berserker Stance). *Sweeping Strikes* and its rage spenders agree on the pack size, so on two targets Arms keeps its single-target cycle instead of holding damage back for a buff that never fires. *Sweeping Strikes* is never started, and is dropped, beside a mob under the party's crowd control.
- **Fury:**
  - Fights in Berserker Stance. At level 60, damage dealers use *Whirlwind* before *Bloodthirst* when both are ready. The build takes Dual-Wield Specialization.
  - Level 60 damage dealers who have learned *Spearing Strike* can use it in Battle Stance when *Whirlwind* and *Bloodthirst* are at least 1.5 seconds away. The standard Fury build does not learn it.
  - Level 60 Fury damage dealers skip automatic *Sunder Armor* on training dummies, on enemies expected to die within 15 seconds, and while another party or raid member's stacks are up. They keep 30 rage for *Bloodthirst* on bosses unless a refresh is due.
  - Queues *Heroic Strike* from 25 rage below level 20, above 30 from levels 20 to 39, and above 50 from level 40.
  - Once Fury can dual wield, `.tb gearup` fits a one-handed weapon in each hand when available. In each quality tier, it favors a slower main hand among weapons within five percent of the best score.
  - While in Berserker Stance, Fury leaves *Thunder Clap* out of its attack and snare choices. The spell needs Battle or Defensive Stance.
  - *Death Wish* can also be used against fighting targets above 25% health and waits until the spell is ready to cast, including its shared cooldown with *Recklessness*.
  - Uses *Retaliation* at high health against 2 or more melee attackers.
  - Rests in Berserker Stance between fights, so there is no Battle/Berserker swap per pull.
- **Feared:** breaks the fear with *Berserker Rage*, falling back to *Death Wish* when *Berserker Rage* cannot be cast (on cooldown, or not learned). Protection reads the same fear row.
- **Snaring:** *Piercing Howl* is cast on the runner the snare pick names and only lands on a mob inside its own 10-yard radius (in a raid, only a runner beside the warrior, whatever the current target); a refused Howl falls back to *Hamstring* on that tick in a dungeon, and in a raid no Hamstring chase follows, not even when the Howl itself fails after it was picked.
- **Execute Phase:** When targets drop below 20% health, *Execute* joins the rotation. A hit spends all available rage. A miss, dodge or parry costs only the base rage.
- **Finishing Runners:** Warriors charge and run after fleeing enemies within 25 yards per [shared runner rules](overview.md#shared-bot-behaviors); *Intercept* closes the last stretch when it is ready.

---

## Custom abilities

- **Master Strike:** Not on ForeverCore yet.
- **Defensive Tactics:** Not on ForeverCore yet.

---

## Utility & interrupts

- **Interrupts:**
  - *Protection:* Relies strictly on *Shield Bash* to remain in Defensive Stance.
  - Warrior tanks delay *Demoralizing Shout* and *Sunder Armor* if spending the rage would leave too little for a learned, ready *Shield Bash* with a shield equipped and an interrupt assigned to them in melee range.
  - *Fury:* Uses *Pummel* (in Berserker Stance).
  - *Arms:* Uses *Pummel* first (stepping into Berserker Stance and back to Battle), falling back to *Shield Bash* without stance dancing.
  - Interrupts only fire on active cast bars or channels; delayed instants never trigger interrupts.
- **Shouts:** Maintains *Battle Shout* on party members (skipping if an equal or stronger *Blessing of Might* is active, or below 10 rage). Protection also maintains *Demoralizing Shout*. *Intimidating Shout* is off in dungeons, raids, and real-player groups unless that bot holds the `aoe fear` strategy ([`.bot strategy`](../play/commands/party-actions.md#strategies) `+aoe fear`; `-aoe fear` restores the default).
- **Rage gates:** *Disarm* needs a target that carries a weapon and 20 rage.
  *Bloodrage* is used on cooldown in combat above 50% health and under 30 rage.
  Arms and Protection queue *Heroic Strike* from 25 rage below level 20, 30 from level 20 to 39 and 40 from level 40.
  Unusable rows are skipped, so low-rage ticks can go to *Sunder Armor* or *Revenge*.

---

## Talent builds

Bots spend one talent point per level from 10 to 60 along a preset build. The server checks each point against the class trait tree before it is spent.

The presets follow the level-60 picks of Forever warriors on aotc.gg (read 2026-11-24): a talent that about 60% of that spec's level-60 players take is spent at their usual rank, while talents players take while levelling and drop by 60 are left out. Automatic levelling keeps the points already spent. Use `.bot talents <bot> reset` to re-spend a build. Points go in the preset's own order, so a levelling bot holds the final build's talents as its level allows.

| Spec Name | Role | 60 Points (Arms / Fury / Protection) | Key Talents |
| :--- | :--- | :--- | :--- |
| **Fury** | Melee DPS | `17 / 34 / 0` | Bloodthirst, Death Wish, Flurry, Dual Wield Specialization, Improved Whirlwind. |
| **Protection** | Tank | `4 / 15 / 32` | Shield Slam, Concussion Blow, Last Stand, Bastion, Defiance. |
| **Arms** | Melee DPS | `32 / 19 / 0` | Mortal Strike, Sweeping Strikes, Weaponmaster, Impale, Spearing Strike. |

---

## Class settings

- [`AiPlayerbot.WarriorGapCloser`](../server/settings/class-behaviour.md#aiplayerbotwarriorgapcloser): Lets warriors open with *Charge* from 8–25 yards and use *Intercept* to rescue a party member; off by default.
- [`AiPlayerbot.AnnounceSunderStacks`](../server/settings/class-behaviour.md#aiplayerbotannouncesunderstacks): Says "5 Sunders" once per elite or boss target when a real player is in the group; off by default.

General combat, tanking, and pull settings are configured in [Combat settings](../server/settings/combat.md).
