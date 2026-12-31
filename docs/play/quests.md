---
id: play-quests
title: Questing with Your Bots
category: play
summary: How to share quests with your bots, ask them to accept nearby quests, and set their reward choices.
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

When the server enables both `AiPlayerbot.QuestsWithPlayer` and `AiPlayerbot.SyncQuestForPlayer`,
your nearby bot can complete your copy of a quest by turning in its own. You still collect your own reward.
