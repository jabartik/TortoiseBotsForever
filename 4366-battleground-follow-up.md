# Battleground behavior #4366

Ranked by expected visibility. Open rows are follow-up tasks.

| Rank | Existing behavior | Change |
| --- | --- | --- |
| 1 | [Shared health ranking](ai/playerbot/policy/bg/BgTargetPolicy.h#L134) | **Built** Vary distance preference. |
| 2 | [Immediate attack trigger](ai/playerbot/strategy/generic/AttackEnemyPlayersStrategy.cpp#L14) | **Open** Vary first reactions. |
| 3 | [Sight for new contacts only](ai/playerbot/strategy/values/EnemyPlayerValue.cpp#L174) | **Open** Pursue hidden attackers to their last seen spot. |
| 4 | [Immediate release](forever/src/host/bg/TbBgQueue.cpp#L877), shared waves | **Built** Vary release timing. |
| 5 | Shared [mount window](ai/playerbot/strategy/actions/CheckMountStateAction.cpp#L316) and [drink triggers](ai/playerbot/strategy/generic/UseFoodStrategy.cpp#L54) | **Open** Vary mount and drink timing. |
| 6 | [Critical-health flee exists](ai/playerbot/strategy/generic/FleeStrategy.cpp#L189) | **Open** Find cover to recover. |
| 7 | Defenders hold fixed posts in [Arathi](ai/playerbot/policy/bg/AbObjectivePolicy.h#L1187) and [Alterac](ai/playerbot/policy/bg/AvObjectivePolicy.h#L355) | **Open** Patrol nearby. |
| 8 | [Threatened bases get help](ai/playerbot/policy/bg/AbObjectivePolicy.h#L745); [roles mostly fixed](ai/playerbot/policy/bg/AvObjectivePolicy.h#L112) | **Open** Swap jobs as pressure shifts. |
| 9 | [Shared gate timing](forever/src/host/bg/TbBgQueue.cpp#L915); [Arathi splits routes](ai/playerbot/policy/bg/AbObjectivePolicy.h#L1112) | **Built** Stagger departures. |
| 10 | [Base alerts absent](forever/src/host/TbHostRaidChat.cpp#L279); [ordinary resurrection exists](ai/playerbot/strategy/values/PartyMemberToResurrect.cpp#L60) | **Open** Call attacks and return for allies when safe. |

Warsong follow-up can stagger departures and vary midfield reactions around flag priorities.

Live play should show spread departures, split targets and varied releases before normal healer waves.
