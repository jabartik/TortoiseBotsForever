---
id: play-quests
title: Questing with Your Bots
category: play
summary: How to share quests with your bots and take nearby quests together.
tags: [quests, sharing]
relates_to:
  - play-commands-whispers
  - server-settings-party
---

# Questing with Your Bots

- Open your quest log and choose **Share Quest**. Your eligible bots in the party can take it if the game allows sharing.
- To take quests the game cannot share, bring your bots within reach of the giver and whisper `accept *` or say it in party chat.

Sharing and `accept *` work with `AiPlayerbot.QuestsWithPlayer` off.

With `AiPlayerbot.QuestsWithPlayer` on, your own living bots in your party can take a quest when you accept it from
a creature or object you can use. Your bots must be within 60 yards on the same map and instance and meet the quest
requirements.
A creature must be alive, out of combat, uncharmed, and at least neutral to the bot. Bots in flight cannot take the quest.
Party-accept quests use the game's normal offer. Use sharing or `accept *` for repeatable quests.
A bot can whisper you why it could not take a quest if bot texts or party chat are on.

To turn in a bot's completed quest, bring the bot to the giver and whisper `talk` to the bot. Select the giver if it is a creature.
