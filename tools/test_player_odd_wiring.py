"""Wiring for the player-odd round: the one friendly quest-giver rule, .bot refusals and the pull docs sentence.

Pure policy tests are tools/test_odd_target_policy.cpp, forever/tools/test_player_commander.cpp (F2 texts) and
forever/tools/test_player_auth.cpp (BotOrGmText). These pins prove the glue calls the rule from AttackersValue::IsValid
(so "has attackers", pickers, healers and pets use it), the player's pull is an explicit order, and F2/F3 stay.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text()


def body(text, start, end):
    i = text.index(start)
    return text[i:text.index(end, i + len(start))]


def check(cond, message):
    if not cond:
        print("FAIL:", message)
        sys.exit(1)


def main():
    policy = read("ai/playerbot/policy/combat/OddTargetPolicy.h")
    for name in ("FriendlyQuestGiverFacts", "FriendlyQuestGiverOffLimits"):
        check(name in policy, f"policy missing {name}")
    for old in ("OddTargetWatch", "kOddTargetNoHealthLossMs", "ProtectedUnitInArea", "NoteDamage"):
        check(old not in policy, f"old stateful rule still in policy: {old}")

    attackers = read("ai/playerbot/strategy/values/AttackersValue.cpp")
    valid = body(attackers, "bool AttackersValue::IsValid(", "bool AttackersValue::IsKeepoutSetAside(")
    check("FriendlyQuestGiverBlocked(target, playerToCheckAgainst)" in valid,
          "AttackersValue::IsValid does not ask the friendly quest-giver rule")
    check("IsQuestGiver()" in attackers and "GetReactionTo(reactionTo) >= REP_NEUTRAL" in attackers,
          "quest giver or reaction fact not fed")
    check("TortoiseBots::bossplan::IsRunMark" in attackers and "AttackersValue::IsTrainingDummyUnit(target)" in attackers,
          "run-named or training-dummy exemption not fed")
    check(attackers.count("runNamed = true") >= 2, "run order or run mark does not exempt a quest giver")
    check("explicit attack target" in attackers and "automated attack target" in attackers,
          "explicit player order or run order not fed")
    real_player = body(attackers, "bool RealPlayerAttacks(", "\n}\n")
    check("RealPlayerAttackCountsAsOrder(IsRealPlayer(player), player->GetVictim() == target)" in real_player,
          "player's own victim is not the only real-player attack order")
    check("GetThreat" not in real_player, "a real player's threat still counts as an order")
    pull_rule = body(attackers, "bool AttackersValue::FriendlyQuestGiverBlocksPull(", "\n}\n")
    check("PlayerPullNeedsExplicitAttackTarget(true, FriendlyQuestGiverTargetFacts(target, player))" in pull_rule,
          "pull quest-giver check does not use the pure rule")
    assist_rule = body(attackers, "bool AttackersValue::FriendlyQuestGiverBlocksAssist(", "\n}\n")
    check("TankAssistQuestGiverBlocked(FriendlyQuestGiverTargetFacts(target, bot), tankFightsIt)" in assist_rule,
          "tank-assist check does not use the pure rule")
    check("tank->GetVictim() == target || target->GetVictim() == tank" in assist_rule,
          "tank-assist check does not test whether the tank really fights the quest giver")

    dps = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
    tank_assist = body(dps, "Unit* GetGroupTankTarget(PlayerbotAI* ai)", "\n    // Whether a live, unpulled pack")
    check("AttackersValue::FriendlyQuestGiverBlocksAssist(target, bot, tank)" in tank_assist,
          "GetGroupTankTarget does not ask the friendly quest-giver assist rule")

    orders = read("forever/src/host/TbOrders.cpp")
    pull_unit = body(orders, "bool CheckPullUnit(Player* bot, ObjectGuid guid,", "\n}\n")
    check("bool fromRun" in pull_unit, "CheckPullUnit does not receive the order provenance")
    check("ai::PullPreflightPassesQuestGiver(fromRun, valid, validIgnoringQuestGiver)" in pull_unit,
          "CheckPullUnit does not use the pure pull-preflight rule")
    check("IsValid(target, bot, nullptr, false, true, true)" in pull_unit,
          "CheckPullUnit does not test the target with the quest-giver rule left out")
    check("CheckPullUnit(bot, spec.unit, spec.fromRun, code, detail)" in orders,
          "PreflightOrder does not pass spec.fromRun to CheckPullUnit")

    ai_cpp = read("ai/playerbot/PlayerbotAI.cpp")
    for name in ("SelfDefenceTarget", "RecentHostileDamager"):
        block = body(ai_cpp, "Unit* PlayerbotAI::" + name + "()", "\n}\n")
        check("FriendlyQuestGiver" not in block and "AttackersValue::IsValid" not in block,
              f"{name} asks the quest-giver rule; self-defence must stay")
    choices = read("ai/playerbot/strategy/actions/ChooseTargetActions.cpp")
    defend = body(choices, "Unit* DefendSelfAction::GetTarget()", "\n}\n")
    check("ai->SelfDefenceTarget()" in defend and "FriendlyQuestGiver" not in defend,
          "DefendSelfAction no longer takes SelfDefenceTarget directly")
    attack_actions = read("ai/playerbot/strategy/actions/AttackAction.cpp")
    valid_target = body(attack_actions, "bool AttackAction::IsTargetValid(", "\n}\n")
    check("FriendlyQuestGiver" not in valid_target and "AttackersValue::IsValid" not in valid_target,
          "AttackAction::IsTargetValid asks the quest-giver rule; self-defence would stop")

    attack = read("ai/playerbot/strategy/actions/AttackAction.cpp")
    usable_pet = body(attack, "Unit* UsablePetAttackTarget(", "\n}\n")
    check("AttackersValue::IsValid(unit, bot, nullptr, false, false)" in usable_pet,
          "UsablePetAttackTarget does not use AttackersValue::IsValid")
    can_pet = body(attack, "bool AttackAction::CanPetAttack(", "bool AttackAction::Attack(")
    check("AttackersValue::IsValid(target, bot, nullptr, false, false)" in can_pet,
          "CanPetAttack does not use AttackersValue::IsValid")

    pull = read("ai/playerbot/strategy/actions/PullActions.cpp")
    execute = body(pull, "bool PullRequestAction::Execute(", "\n}\n")
    check(execute.index("bool const playerOrdered") < execute.index("AttackersValue::IsValid(target, bot, nullptr, false)"),
          "pull provenance must be known before validation")
    check("AttackersValue::IsTrainingDummyUnit(target)" in execute, "training dummy pull is not ordered")
    check("playerOrdered && AttackersValue::FriendlyQuestGiverBlocksPull(target, bot)" in execute,
          "player pull does not mark the target explicit only when the quest-giver rule blocks it")
    check(execute.count('GetValue<ObjectGuid>("explicit attack target")->Set(target->GetGUID())') == 1,
          "every player pull still sets the explicit attack target")

    spell = read("ai/playerbot/strategy/actions/GenericSpellActions.cpp")
    check("ProtectedUnitInArea" not in spell and "ProtectedAreaBlocks" not in spell,
          "old area guard still in GenericSpellActions")
    feed = read("forever/src/host/TbHostBehaviourFeed.cpp")
    check("oddtarget" not in feed, "old damage hook still in behaviour feed")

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
