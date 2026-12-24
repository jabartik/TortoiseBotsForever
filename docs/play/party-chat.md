---
id: play-party-chat
title: Party Chat with Your Bots
category: play
summary: What bots say in party chat when you lead them, when they drink or run dry, when a party member dies, and when they find a quest or key item they must keep for you.
tags: [party, chat, healers, loot, death]
relates_to:
  - play-commands-party-actions
  - play-dungeons-and-raids
  - server-settings-party
---

# Party Chat with Your Bots

With `TortoiseBots.PartyChat.Enable = 1` (the default), bots tell the real players of their **party** what they are doing. The lines are plain English and go to party chat only. A party with no real player in it hears nothing (a dungeon run of bots alone is silent). A raid with more than five members hears only the healers' lines. A battleground or arena hears nothing.

## Drinking and mana

- **Healer starting to drink**: a healer bot out of combat below 30 % mana says `Drinking, 20% mana, wait for me please.` when it sits down to drink. It says nothing if the real player beside it is drinking too.
- **Healer almost out in a fight**: a healer bot in combat below 10 % mana says `I am almost out of mana.`
- **Other mana users**: out of combat below 30 % when they start to drink, and only while the real player is more than 30 yards away or moving away.
- **Limits**: at most one line of each kind per bot in 60 seconds.
- **Ready**: when the last drinking healer that had spoken reaches more than 80 % mana, that healer says `Ready.`

## A party member dies

Read against the same rule the bots use to choose a healer for a resurrection: a living party member on the dead member's map who knows an out-of-combat resurrection (priest Resurrection, paladin Redemption, shaman Ancestral Spirit, druid Revive).

- When a living bot can raise the dead member, a healer bot first says `<name> is down, I will raise them after the fight.`
- When no living party member can raise them, one living bot says `<name> is down and nobody here can raise them.`
- The line is said once per death. If only the real player can raise, no bot promises a raise and no bot says nobody can.

## Quest and key items

A bot leaves a quest-starting or quest-serving item, or a key item used in the dungeon, in a chest, barrel, object or corpse when a real player of the party stands within 60 yards and could take it.

If no real player nearby can take it, the bot takes it and says `I took <item link>. Type '.bot use <BotName>' and I will use it.` Stand beside the object the item is for and type the command; the bot walks to the nearest usable object and uses it.

## Other party lines

- A bot that releases its spirit inside an instance says `I will come back from the entrance.` (outside an instance it still says `Meet me at the graveyard`).
- The conjured food or water a mage hands out at the start is announced once for the whole hand-out (`Handing out <item>`), not once for each receiver.
- A bot that cannot find a place to flee logs the fact for the debug trace instead of whispering it to you.

## Texts and configuration

The lines come from the world table `ai_playerbot_texts`, rows `party_chat_*` shipped by `forever/sql/world/2026_12_24_14_tortoisebots_party_chat_texts.sql`. A server owner can edit those rows to change the wording. The table is read when the bot engine loads its configuration; a restart applies a change.

The single switch is `TortoiseBots.PartyChat.Enable` in `tortoisebots.conf` (default `1`). With it at `0` no party chat line is sent; `.reload config` applies it. See [Party settings](../server/settings/party.md#party-chat-lines) for the server description.
