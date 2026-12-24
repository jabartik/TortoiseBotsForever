"""Wiring for the player-odd round: odd-target rules, .bot refusals and the pull docs sentence.

Pure policy tests are tools/test_odd_target_policy.cpp, forever/tools/test_player_commander.cpp (F2 texts) and
forever/tools/test_player_auth.cpp (BotOrGmText). These pins prove the glue calls the rule and the player surface uses
the one helper.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


def check(cond, message):
    if not cond:
        print("FAIL:", message)
        sys.exit(1)


def main():
    policy = read("ai/playerbot/policy/combat/OddTargetPolicy.h")
    for name in ("OddTargetExempt", "OddTargetNoProgress", "OddTargetDrops", "ProtectedTargetNeverPicked",
                 "ProtectedAreaBlocks", "class OddTargetWatch", "ObservedImmortal"):
        check(name in policy, f"policy missing {name}")

    glue = read("ai/playerbot/strategy/values/OddTargetHelpers.h")
    for name in ("BlocksPick", "ProtectedUnitInArea", "NoteDamage", "OddFactsOf", "ProtectedFactsOf"):
        check(name in glue, f"glue missing {name}")
    check("CREATURE_STATIC_FLAG_UNKILLABLE" in glue, "core cannot-die flag not read")
    check("IsQuestGiver()" in glue, "quest giver fact not read")
    check("IsTotem()" in glue and "IsTrainingDummyUnit" in glue, "exemptions not fed")

    check("::ai::oddtarget::BlocksPick(target, player)" in read("ai/playerbot/strategy/values/PossibleAttackTargetsValue.cpp"),
          "possible attack targets does not ask the odd-target rule")
    attack = read("ai/playerbot/strategy/actions/AttackAction.cpp")
    check("::ai::oddtarget::BlocksPick(target, bot, explicitPlayerOrder)" in attack,
          "AttackAction does not pass the player-order exemption")
    check("::ai::oddtarget::BlocksPick" in read("ai/playerbot/strategy/values/GrindTargetValue.cpp"),
          "grind pick bypasses the odd-target rule")
    check("::ai::oddtarget::BlocksPick" in read("ai/playerbot/strategy/actions/PullActions.cpp"),
          "automatic pull bypasses the odd-target rule")
    spell = read("ai/playerbot/strategy/actions/GenericSpellActions.cpp")
    check("::ai::oddtarget::ProtectedUnitInArea" in spell and "ProtectedAreaBlocks" in spell,
          "area threat cast does not check protected units")
    check("::ai::oddtarget::NoteDamage" in read("forever/src/host/TbHostBehaviourFeed.cpp"),
          "damage hook does not feed the odd-target watch")

    auth = read("forever/src/host/player/TbPlayerAuthPure.h")
    check("BotOrGmText" in auth, "F2 shared helper missing")
    for path in ("forever/src/host/cmd/TbPlace.cpp", "forever/src/host/player/TbPlayerCommanderPure.h",
                 "forever/src/host/player/TbPlayerCmdOrders.cpp", "forever/src/host/cmd/TbCmdOrders.cpp",
                 "forever/src/host/cmd/TbCmdTasks.cpp"):
        check("BotOrGmText" in read(path), f"{path} does not use the shared .bot/.tb text helper")
    check("CallerIsGameMaster" in read("forever/src/host/player/TbPlayerGmContext.h"), "GM caller helper missing")

    docs = read("docs/play/commands/party-actions.md")
    check("skull mark alone does not pull" in docs and "pull rti skull" in docs, "F3 docs sentence missing")

    print("PASS: player-odd wiring")


if __name__ == "__main__":
    main()
