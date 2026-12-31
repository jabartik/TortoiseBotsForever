[![Support on Ko-fi](https://img.shields.io/badge/Ko--fi-support-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/sagiroth)
[![Discord](https://img.shields.io/badge/Discord-join-5865F2?logo=discord&logoColor=white)](https://discord.gg/A2QeKRtHcb)

# TortoiseBots for ForeverCore

The native PlayerBots module for **ForeverCore**
([`Karrz1/ForeverCore`](https://github.com/Karrz1/ForeverCore), branch `forever`), the server for the WoW Forever
(Classic 1.60.1) client. It is a standalone module: [TortoiseBots](https://gitlab.com/tortoisebots/TortoiseBots), the module
for Tortoise WoW 1.18.1, is a separate repository and the source of the ported behaviour, not a second build of this one.
This is an unofficial, community-driven project made for educational purposes, not affiliated with Blizzard
Entertainment, Turtle WoW or the WoW Forever project.

The module plugs into the core's module system (`src/modules/`) and does not change the core: it uses only the core's
public game API and script hooks. Bots are ordinary characters that the module logs in as headless sessions, with no
game client. The core builds and runs the same without the module.

> [!TIP]
> **New here? Start with [Getting Started](docs/play/getting-started.md).**
> It covers client setup, the [TortoiseBotsForeverManager](https://gitlab.com/tortoisebots/TortoiseBotsForeverManager)
> (`/tbfm`) addon, and bringing your own characters into your party. No GameMaster account is needed: players use
> `.bot` or the addon. On someone else's server, type `.bot features` to see the switches it has on.
> Server owners can go through the [feature table](docs/play/features.md) and turn on what they want. Each row says whether
> it is on by default and which flag enables it.

### 🐢 Vision

The same as TortoiseBots: the server should feel like a living, populated server for a player who plays alone. The
player levels and gears up at their own pace, and bots fill the world and their group the way real players would.

- **Organic living world:** Pool bots quest, grind and travel by foot, flight path and boat.
- **Progression:** Bots can equip better gear they loot. By default, new pool bots starting at level 5 or higher get a gear kit.
- **Player control first:** Give your party direct orders through chat or the addon.
- **Modern AI standard:** Gameplay and class AI adapt modern mod-playerbots behavior.

### ✨ Highlights

- [Your Own Characters](docs/play/features.md#your-own-characters): Log your own characters in as bots, summon them and
  take them into your party.
- [Hired Companions](docs/play/features.md#hired-companions): Hire temporary bots at a recruiter.
  Hiring away from a recruiter is off by default.
- [Party Controls](docs/play/features.md#party-controls): Follow, stay, attack, pull and pullback, focus, roles, and the
  addon's action buttons.
- [Combat & Classes](docs/play/features.md#combat--classes): Combat rotations for all nine classes and roles based
  on talents.
- [Dungeons](docs/play/features.md#dungeons--raids): Bots fight, interrupt and loot in your party.
  Use `.bot run` to let a bot lead a stored dungeon route.
- [The Living World](docs/play/features.md#the-living-world): A pool of free bots that log in on a schedule, quest,
  grind, level and travel on their own.
- [Guild Orders](docs/play/features.md#guild-orders): Use the addon's Guild tab to order eligible bots to farm or
  craft for the guild bank. Buy orders are off by default.
- [Economy](docs/play/features.md#economy-auction-house): Free bots list their own loot on the Auction House.
- [Group Finder](docs/play/features.md#dungeon-fill--battlegrounds): For five-player dungeons, free bots can fill
  open roles after a wait (15 seconds by default). Searches can show bot-led groups.
  Use `.bot lfg join` to request fill directly.
- [Battlegrounds](docs/world/queues.md#battlegrounds-warsong-gulch-arathi-basin-alterac-valley-and-the-random-queue):
  Bots fill player queues for Warsong Gulch and Arathi Basin by default. You can also enable Alterac Valley.
- [Server & Monitoring](docs/play/features.md#server--monitoring): The dashboard feed is on by default.
  The dashboard program shows a live map, bot roster and character profiles.

The module ships 34 [five-player dungeon routes](docs/play/dungeon-reference.md#shipped-plans), counting wings separately. Bots have led proven runs on 33 of them.
Raid runs are off by default and have no proven clear. Some raids still lack boss rules.
Arena queues get no bot fill. Turtle WoW custom content is unavailable.
See [Known limitations](docs/play/known-limitations.md).

## 📚 Documentation

| Guide / Reference | Description |
| :--- | :--- |
| **[Getting Started](docs/play/getting-started.md)** | **Start here:** client setup, `/tbfm` addon, your own characters as bots, first party |
| [First Questions](docs/play/first-questions.md) | Short answers for new players and server owners |
| [What Bots Can Do](docs/play/features.md) | Feature catalog, defaults, and configuration flags |
| [Known Limitations](docs/play/known-limitations.md) | Missing features and timers |
| [Glossary](docs/play/glossary.md) | Abbreviations and TortoiseBots terms |
| [Documentation Start Page](docs/README.md) | Guides by task and audience |
| [Player Commands](docs/play/commands/README.md) | `.bot` command reference and the addon |
| [Class AI & Rotations](docs/classes/overview.md) | Rotations, specs and roles for all classes |
| [Dungeons & Raids](docs/play/dungeons-and-raids.md) | Pulls, crowd control and wipe recovery |
| [Living World](docs/world/living-world.md) | Roaming, questing, vendor trips and gear |
| [Configuration & Tuning](docs/server/configuration.md) | Settings reference and configuration files |
| [Admin Commands](docs/server/admin-commands.md) | `.tb` commands for GameMasters and the console |
| [Observability Dashboard](docs/server/dashboard.md) | Web dashboard and live map |
| [Architecture](docs/developers/architecture.md) | Module rules, headless sessions and host seams |

## 🛠️ Quick Build

With the shipped settings, the server and its database on one machine need at least 12 GB of RAM
(16 GB recommended; measured on our test servers). See [Requirements](docs/server/install.md#requirements).

Use ForeverCore 0.1.45.1 at the commit in [`forever/PINNED_CORE`](forever/PINNED_CORE) on branch `forever`.
From the root of that checkout, clone the module into `src/modules/TortoiseBots`.
Build from the core root. The core’s `forever-bots` branch adds PlayerbotV2.
Leave `BUILD_PLAYERBOT_V2` off (the default). CMake rejects a build with both bot modules enabled.

```bash
# Inside your ForeverCore checkout on Linux
git clone https://gitlab.com/tortoisebots/TortoiseBotsForever.git src/modules/TortoiseBots
git checkout --detach "$(cat src/modules/TortoiseBots/forever/PINNED_CORE)"

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PWD/install" \
  -DBUILD_TORTOISEBOTS=1 -DTORTOISEBOTS_SLICE1=ON
cmake --build build --parallel
cmake --install build
```

- `BUILD_TORTOISEBOTS` builds the module. `TORTOISEBOTS_SLICE1` adds the bot engine and `.bot` commands.
  Both build options are off by default. With the module alone, a GameMaster can log bots in without bot AI.
- Install puts `tortoisebots.conf.dist` and, with the engine, `aiplayerbot.conf.dist` in `worldserver.conf.d/`.
  Copy the first to `worldserver.conf.d/tortoisebots.conf`. Copy the second to `aiplayerbot.conf` beside `worldserver.conf`. The module reports a missing engine config at startup.
- With the engine configured, the module, pool and battleground fill are on by default.
  The pool's base target is `TortoiseBots.Pool.TargetOnline = 20`. Set `TortoiseBots.Enable = 0` to turn the module off, or turn off the pool and battleground fill for a quiet server.
- The install also copies the dashboard program if available and generated map art if present.
- Set up SQL for the world, characters and hotfixes databases using the [SQL instructions](forever/sql/README.md).
  The core applies the SQL when the module’s folders are listed in `updates_include`.

See [Install](docs/server/install.md) for prerequisites and the Windows build, and
[Configuration & Tuning](docs/server/configuration.md) for settings.

### For developers

- [`forever/docs/PORT-PLAN.md`](forever/docs/PORT-PLAN.md): how the port works (a standalone ForeverCore module,
  vertical slices) and its rules.
- [`forever/docs/CENSUS.md`](forever/docs/CENSUS.md): the compile check of the bot brain on ForeverCore (the state
  today on top, then the history of the port).
- [`forever/docs/UNPORTED.md`](forever/docs/UNPORTED.md): engine parts that still answer "not ported yet".

## 🙏 Credit

TortoiseBots is made by **Sagiroth**. The in-game attribution line (`by Sagiroth`, source URL, licence) stays visible in
every build (see [`NOTICE.md`](NOTICE.md#attribution-author-notice)).

### ☕ Support

If you enjoy TortoiseBots and would like to support its development, you can buy me a coffee on
[**Ko-fi**](https://ko-fi.com/sagiroth). It's completely optional: every feature stays free and open for everyone.

## 📜 License

Licensed under **AGPL-3.0-or-later** ([`LICENSE`](LICENSE)). Donor code keeps its own notices; see
[`NOTICE.md`](NOTICE.md).

**Disclaimer:**

- TortoiseBots is a non-commercial hobby project. Donations (Ko-fi) only support development. They buy no access,
  features or service, and are not tied to any server.
- The author is not affiliated with any server that uses this code, and is not responsible for how third parties use it.
- Not affiliated with Blizzard Entertainment, Turtle WoW or the WoW Forever project. World of Warcraft is a trademark of
  Blizzard Entertainment.
