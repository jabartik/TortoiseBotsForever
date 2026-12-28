---
id: play-first-questions
title: First Questions
category: play
summary: Short answers to the questions a new player or a new server owner asks first, with the exact commands and settings.
tags: [getting-started, questions, help, faq]
relates_to:
  - play-getting-started
  - play-dungeons-and-raids
  - play-known-limitations
  - server-install
---

# First Questions

Short answers for players and server owners. Type the `.bot` commands in the game chat. `<Name>` is the name of a bot.

## For players

### What do I need in the game?

TortoiseBots runs on a ForeverCore server for the WoW Forever client. You do not have to install anything. The [TortoiseBotsForeverManager addon](commands/addon.md) is optional and gives you buttons for the commands. Your server owner tells you how to connect to the server.

### How do I get bots?

Type `.bot add <Name>` to bring in another character of your own account as a bot. You can also pay game money for a temporary companion through a `<Mercenary Hire>` recruiter’s menu in an inn. The chat command `.bot hire <class>` needs `AiPlayerbot.HireAnywhere = 1`, which is off by default. `.bot who` lists the bots you can give orders to. See [Getting Started](getting-started.md).

### How many bots can I have?

With the default settings, four characters of your own and four hired companions, but a party has room for only five members, you included. The server owner sets the limits with `TortoiseBots.Player.MaxBots` and `AiPlayerbot.HireMaxBotsPerPlayer`. To add more bots to the same group, the server must allow raids (`TortoiseBots.Raid.Enable`, off by default).

### How do I give a bot an order?

Use `.bot follow <Name>`, `.bot stay <Name>`, `.bot attack <Name>` or `.bot flee <Name>`. For `attack`, select the enemy first. You can also write the word `follow` or `stay` in party chat, or whisper it to one bot. `.bot help` shows command syntax and what each command does.

### Why does my bot stand still?

Type `.bot stats <Name>` to see whether the bot follows, stays or is free. If it was told to stay, `.bot follow <Name>` lets it move again. If a dungeon run is active, `.bot run status` says what the run waits for. A dead bot also does not move; see the next questions.

### A bot died. How do I get it back?

Type `.bot revive <Name>`, or `.bot revive all`. Add `here` to raise the bot and bring it to you. With `here`, an active summon wait blocks the raise too. Without `here`, the summon wait does not block the raise. You must be alive and both of you must be out of combat. Summon and revive have separate waits of 300 seconds per bot by default. See [Getting Started](getting-started.md#your-first-party) for the wait setting. The server can turn off player revive with `TortoiseBots.Player.Revive = 0`.

### What happens when I die?

A party bot that knows a resurrection spell can raise you when the fight is over. A druid that knows Rebirth can use it if no living priest, paladin or shaman in the party is near the body. You can also release and walk back as usual. In a dungeon run with you in it, the run waits for you and tells you in chat if your bots cannot raise you and what to type.

### What happens when I lose the connection or log out?

Your own `.bot add` characters log out with you at once, and a run that they made ends. A hired companion waits 300 seconds by default before dismissal. The server uses the shorter of the two [grace periods](known-limitations.md#timers-and-behaviour-you-will-notice). A restart ends the hire without a refund.

### How do I get my bots back afterwards?

Log in and type `.bot add <Name>` for each of them, then `.bot summon <Name>` if a bot is somewhere else. After a lost connection (not after you log out) the server adds your own `.bot add` bots that were in your party again by itself, when you log back in on the same character within 10 minutes (`TortoiseBots.Player.ReturnBotsMinutes`; a server can change the time or set `0` to switch it off). A hired companion that was dismissed must be hired again.

### How do I start a dungeon?

Make a party with a bot that can tank, a healer and damage dealers, and go into the dungeon together. Then type `.bot run start`: the bots lead the way along a stored route. Use `.bot run status`, `.bot run pause`, `.bot run resume` and `.bot run stop` while it runs. To lead the party yourself with a bot as tank, type `.bot run start lead=player`.

### Can I be the tank of a dungeon run?

Normally a warrior, druid or paladin bot tanks the run. If the server enables `TortoiseBots.Run.PlayerTankGuide` (off by default), you can tank with `.bot run start [<plan>] tank <your name>` and use the run as a [guide](dungeon-run-leader.md#player-tank-guide). You can also tank a dungeon without starting a run.

### Which dungeons work?

`.bot run list` shows stored routes. Use the [dungeon reference](dungeon-reference.md) to find routes marked `Proven`. That means bots finished the listed steps and bosses at the level shown. The reference lists any bosses they skipped. Player-led runs have less evidence, and raid routes are drafts.

## For server owners

### How can I check the bots’ cost to my server?

A new install targets 20 free bots online. Lower `TortoiseBots.Pool.TargetOnline` for fewer or set `TortoiseBots.Pool.Enable = 0` to turn the pool off. A game master can read the time the module uses with `.tb perf`.

### How do I turn the bots off?

`TortoiseBots.Enable = 0` in `tortoisebots.conf` stops the module. `TortoiseBots.Player.Commands = 0` turns off player orders. Players can still use `.bot version` and its aliases, `.bot features`, `.bot offers`, `.bot language` and `.bot raidchat` when orders are off. The documentation does not yet describe how to remove the module's database tables.

### Which version do I install?

A plain `git clone` checks out the development branch, `dev`. For a release, check out its tag, for example
`git checkout v1.0.0`. See the [releases page](https://gitlab.com/tortoisebots/TortoiseBotsForever/-/releases).
`.bot version` shows the version the server runs. A clean release build shows the release number. Other builds use
`VERSION.txt` plus a short commit, such as `1.0.0+0123456789`, or `+unknown` when the commit is unavailable.
Tracked local changes add `-modified`.

### How do I update?

Back up your databases and config files first. Then follow [Updating](../server/install.md#updating). When the file `forever/PINNED_CORE` has changed, update ForeverCore and its database files to that commit as well. A line in your config file keeps its old value, also when the default has changed.

### Where do I report a fault?

Open an issue at [gitlab.com/tortoisebots/TortoiseBotsForever](https://gitlab.com/tortoisebots/TortoiseBotsForever/-/issues), or ask on [Discord](https://discord.gg/A2QeKRtHcb). Write what you did, what you expected and what happened, and the first `TortoiseBots: version:` line from `.bot version`. It gives the version and both commits. Owners can also use `.tb version` on the console. For a dungeon run, include the output of `.bot run status`. Do not post passwords or server addresses.
