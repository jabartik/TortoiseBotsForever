---
id: play-quests
title: Questing with Your Bots
category: play
summary: How to share quests, take and turn in quests with your bots, and set their reward choices.
tags: [quests, sharing, rewards]
relates_to:
  - play-commands-whispers
  - server-settings-party
---

# Questing with Your Bots

- Open your quest log and choose **Share Quest**. Your eligible bots in the party can take it if the game allows sharing.
- To take quests the game cannot share, bring your bots within reach of the giver and whisper `accept *` or say it in party chat.
- Use `quest reward auto`, `quest reward list` or `quest reward ask` to set how a bot picks a reward with choices.

Sharing and `accept *` work with `AiPlayerbot.QuestsWithPlayer` off.

With `AiPlayerbot.QuestsWithPlayer` on, your own living bots in your party can take a quest when you accept it from
a creature or object. They must be within 60 yards on the same map and instance and meet the quest requirements.
Party-accept quests use the game's normal offer. A bot can tell you why it could not take a quest if bot texts or party chat are on.

When you turn a quest in, those bots can turn in their completed copies if they are also within 60 yards of the same giver.
They use their current reward choice setting.

- `AiPlayerbot.SyncQuestWithPlayer` also completes a bot's unfinished copy at hand-in. The game still checks the reward requirements.
- `AiPlayerbot.SyncQuestForPlayer` lets a nearby bot's turn-in complete your copy. You still collect your own reward.
