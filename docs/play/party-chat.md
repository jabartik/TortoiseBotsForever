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

With `TortoiseBots.PartyChat.Enable = 1` (off by default; the server owner turns it on), bots tell the real players of their **party** what they are doing. The lines are plain English and go to party chat only. A party with no real player in it hears nothing (a dungeon run of bots alone is silent). A raid with more than five members hears only the healers' lines. A battleground or arena hears nothing.

## Drinking and mana

- **Healer starting to drink**: a healer bot out of combat below 30 % mana says `Drinking, 20% mana, wait for me please.` when it sits down to drink. It says nothing if the real player beside it is drinking too.
- **Healer almost out in a fight**: a healer bot in combat below 10 % mana says `I am almost out of mana.`
- **Other mana users**: out of combat below 30 % when they start to drink, and only while the real player is more than 30 yards away or moving away.
- **Limits**: at most one line of each kind per bot in 60 seconds. The healers of a party or raid share that limit: when one has said a kind of healer line, another does not say the same kind within those 60 seconds. In a raid, when several would say it at the same moment, the one with the least mana speaks. A `Ready.` held back by the limit is said when the 60 seconds end, if the healers are still above 80 % mana then.
- **Ready**: when the last drinking healer that had spoken, or was kept quiet by that limit, reaches more than 80 % mana, that healer says `Ready.`

## A party member dies

For these messages, a raiser is a living party member on the same map and in the same instance as the dead member.
They must know an out-of-combat resurrection (priest Resurrection, paladin Redemption, shaman Ancestral Spirit, druid
Revive) or carry an item that casts one. A real player's class and spell book are checked. A warrior with a
resurrection item can count as a raiser.

- When a living bot can raise the dead member, a healer bot first says `<name> is down.` The line states the death only; the bot does not promise a raise.
- When no living party member can raise them, one living bot says `<name> is down and nobody here can raise them.`
- The line is said once per death. If only the real player can raise, no bot says either line.

## Quest and key items

With `TortoiseBots.PartyChat.LeaveQuestItems = 1` (off by default) a bot leaves a quest-starting or quest-serving item, or a key item used in the dungeon, in a chest, barrel, object or corpse only when a real player of the party can really take **that item now**: he is alive, on the same map and instance, within 60 yards and in line of sight, has the loot right for the slot, has a free bag slot, and the item is on his quest or is a key item he may hold.

- An explicit loot order always wins: a player who told the bot to loot, a dungeon run's loot step or a plan row never leaves the ordered item.
- A free-for-all quest item is one copy per player: the bot takes its own copy, which takes nothing from the player.
- An item the bot won by a roll is never left behind.
- A left item is left for 60 seconds at most; after that the bot takes it when it may and says so.

If no real player nearby can take it, the bot takes it and says `I took <item link>. If it is used on an object, type '.bot use <BotName>' and I will use it.` Stand beside the object the item is for and type the command; the bot walks to the nearest usable object and uses it. The take line is said at most once per bot in 60 seconds and only when the item really reached its bags.

## Other party lines

- A bot that releases its spirit inside a dungeon says `I will come back from the entrance.` when the release will revive it at the dungeon's entrance (not in a battleground, and not when it falls back to the home bind). Outside an instance it still says `Meet me at the graveyard`.
- The conjured food or water a mage hands out at the start is announced once for the whole hand-out (`Handing out <item>`), not once for each receiver.
- A bot that cannot find a place to flee logs the fact for the debug trace instead of whispering it to you.

## Texts and configuration

The lines come from the world table `ai_playerbot_texts`, rows `party_chat_*` shipped by `forever/sql/world/2026_12_24_18_tortoisebots_party_chat_texts.sql`. A server owner can edit those rows to change the wording. The table is read when the bot engine loads its configuration; a restart applies a change.

The switch is `TortoiseBots.PartyChat.Enable` in `tortoisebots.conf` (default `0`). With it at `0` none of these lines is sent (a hand-out and the release are told in the old plain words); `.reload config` applies it. The item-leaving rule has its own switch, `TortoiseBots.PartyChat.LeaveQuestItems` (default `0`: the bot takes the item at once), and also follows the bots' usual loot behaviour (with the `loot` behaviour off, `.bot behavior <bot|party|raid> loot off`, the bots do not automatically loot or leave items). See [Party settings](../server/settings/party.md#party-chat-lines) for the server description.
