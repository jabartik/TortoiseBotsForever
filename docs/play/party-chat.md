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

With `TortoiseBots.PartyChat.Enable = 1` (off by default), bots can send English lines to real players in their party. Raids with more than five members get mana and ready lines only. The party lines are skipped in battlegrounds and arenas. The release and hand-out replies go to the requester.

## Drinking and mana

- **Healer starting to drink**: a healer bot out of combat below 30 % mana announces its current mana percentage when it sits down to drink, for example `Drinking, 29% mana, wait for me please.` It says nothing if the real player beside it is drinking too.
- **Healer almost out in a fight**: a healer bot in combat below 10 % mana says `I am almost out of mana.`
- **Other mana users**: out of combat below 30 % when they start to drink, and only while the real player is more than 30 yards away or moving away. They stay quiet if the player is drinking beside them.
- **Out of water**. An owned bot below 40% mana and out of combat asks for usable water at most once every ten minutes in its owner's player-led party. It asks you to trade it water, and names a party mage bot for `.bot service <mage> conjure water` when one is present. It suggests [maintenance](commands/roster-and-hiring.md#maintenance) only when the server owner has switched maintenance on (off by default).
- **Limits**: at most one line of each kind per bot in 60 seconds. The healers of a party or raid share that limit: when one has said a kind of healer line, another does not say the same kind within those 60 seconds. In a raid, when several would say it at the same moment, the one with the least mana speaks. A `Ready.` held back by the limit is said when the 60 seconds end, if the healers are still above 80 % mana then.
- **Ready**: when the last drinking healer that had spoken, or was kept quiet by that limit, reaches more than 80 % mana, that healer says `Ready.`

## A party member dies

For these messages, a raiser is a living party member on the same map and in the same instance as the dead member.
They must know an out-of-combat resurrection (priest Resurrection, paladin Redemption, shaman Ancestral Spirit, druid
Revive) or carry an item that casts one. A real player's class and spell book are checked. A warrior with a
resurrection item can count as a raiser.

- When a living bot can raise the dead member, that bot says `<name> is down.` A healer speaks first if a healer can raise them.
- When no living party member can raise them, one living bot says `<name> is down and nobody here can raise them.`
- The line is said once per death. If only the real player can raise, no bot says either line.

## Quest and key items

With `TortoiseBots.PartyChat.LeaveQuestItems = 1` (off by default) a bot leaves a quest-starting or quest-serving item, or a key item used in the dungeon, in a chest, barrel, object or corpse only when a real player in the party can take it. The player must be alive, in the same map and instance, within 60 yards of the loot and able to see it. They need loot rights and room in their bags.

- An explicit loot order always wins: a player who told the bot to loot, a dungeon run's loot step or a plan row never leaves the ordered item.
- A free-for-all quest item is one copy per player: the bot takes its own copy, which takes nothing from the player.
- An item the bot won by a roll is never left behind.
- The bot sets the item aside for up to 60 seconds. It can then take the item and announce it.

If no real player nearby can take it, or the wait ends, the bot can take it and say `I took <item link>. If it is used on an object, type '.bot use <BotName>' and I will use it.` Stand beside the object the item is for and type the command. The bot tries to use an eligible nearby object. The bot can say this once every 60 seconds, after the item reaches its bags.

## Other party lines

- A bot that releases its spirit inside a dungeon says `I will come back from the entrance.` when the release will revive it at the dungeon's entrance (not in a battleground, and not when it falls back to the home bind). Outside an instance it still says `Meet me at the graveyard`.
- After a mage hands out conjured food or water, it can say `Handing out <item>.` once every 60 seconds.
- If a bot cannot find a place to flee, it records `Nowhere to flee` in the debug trace.

## Texts and configuration

The lines come from the world table `ai_playerbot_texts`, rows `party_chat_*` shipped by `forever/sql/world/2026_12_24_18_tortoisebots_party_chat_texts.sql` and `forever/sql/world/2026_12_31_01_tortoisebots_party_chat_water.sql`. A server owner can edit those rows to change the wording. A restart loads edited rows.

Use `.reload config` to apply switch changes. Switching party chat on needs a restart if both it and `TortoiseBots.BotTexts.Enable` were off at start. With the chat switch off, the hand-out and release still use their usual replies. The item-leaving rule also follows the bots’ loot behaviour. If you turn off automatic loot, the bots neither take nor set aside that loot. Type `.bot behavior <Name> loot off` for one bot or use `party` or `raid` in place of its name. See [Party settings](../server/settings/party.md#party-chat-lines).
