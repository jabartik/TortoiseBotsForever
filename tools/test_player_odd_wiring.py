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
    for name in ("FriendlyQuestGiverFacts", "FriendlyQuestGiverOffLimits",
                 "victimIsGroupMemberOrPet", "playerOrTankFightsHim"):
        check(name in policy, f"policy missing {name}")
    for old in ("OddTargetWatch", "kOddTargetNoHealthLossMs", "ProtectedUnitInArea", "NoteDamage"):
        check(old not in policy, f"old stateful rule still in policy: {old}")

    # One rule, no second copy: the older variants are gone everywhere.
    gone = ("PlayerPullNeedsExplicitAttackTarget", "TankAssistQuestGiverBlocked", "PullPreflightPassesQuestGiver",
            "FriendlyQuestGiverBlocksPull", "FriendlyQuestGiverBlocksAssist")
    for path in ("ai/playerbot/policy/combat/OddTargetPolicy.h", "ai/playerbot/strategy/values/AttackersValue.h",
                 "ai/playerbot/strategy/values/AttackersValue.cpp", "ai/playerbot/strategy/values/DpsTargetValue.cpp",
                 "ai/playerbot/strategy/actions/PullActions.cpp", "forever/src/host/TbOrders.cpp"):
        text = read(path)
        for old in gone:
            check(old not in text, f"old rule variant {old} still in {path}")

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

    # The facts glue: (a) his victim is a group member or a pet of one, (b) the player or a tank has him as
    # their own victim (GetVictim, not a tank's mere GetTarget selection), (c) orders as before.
    party = body(attackers, "bool GroupPartyMember(", "\n}\n")
    check("candidate->GetGroup() == group" in party, "group membership is not checked")
    victim = body(attackers, "bool QuestGiverVictimIsOurs(", "\n}\n")
    check("target->GetVictim()" in victim and "GetCharmerOrOwnerPlayerOrPlayerItself()" in victim,
          "healer/player/pet victim is not resolved to a group member")
    fights = body(attackers, "bool PlayerOrTankFightsQuestGiver(", "\n}\n")
    check("member->GetVictim() == target" in fights, "member's own victim is not checked")
    check("PlayerbotAI::IsTank(member)" in fights and "IsRealPlayer(member)" in fights,
          "the player-or-tank member restriction is missing")
    check("GetTarget(" not in fights, "a tank's mere selection still counts as fighting him")
    facts = body(attackers, "FriendlyQuestGiverFacts FriendlyQuestGiverTargetFacts(", "\n}\n")
    check("facts.victimIsGroupMemberOrPet = QuestGiverVictimIsOurs(target, viewer)" in facts,
          "victim fact not fed")
    check("facts.playerOrTankFightsHim = PlayerOrTankFightsQuestGiver(target, viewer)" in facts,
          "fight fact not fed")
    rule = body(attackers, "bool AttackersValue::FriendlyQuestGiverBlocked(", "\n}\n")
    check("FriendlyQuestGiverOffLimits(facts)" in rule, "AttackersValue glue does not ask the pure rule")
    check("facts.playerOrdered = facts.playerOrdered || orderNamesHim" in rule, "pull order fact not fed")

    invalid = read("ai/playerbot/strategy/values/InvalidTargetValue.cpp")
    check("AttackersValue::FriendlyQuestGiverBlocked(target, bot)" in invalid,
          "InvalidTargetValue does not ask the friendly quest-giver rule")
    check(invalid.index("AttackersValue::FriendlyQuestGiverBlocked(target, bot)") <
          invalid.index("PossibleAttackTargetsValue::IsValid(target, bot"),
          "InvalidTargetValue checks the rule after the possible-target fallback")

    dps = read("ai/playerbot/strategy/values/DpsTargetValue.cpp")
    tank_assist = body(dps, "Unit* GetGroupTankTarget(PlayerbotAI* ai", "\n    ai::RunnerGuardScope RunnerGuardScopeOf")
    check("AttackersValue::FriendlyQuestGiverBlocked(target, bot)" in tank_assist,
          "GetGroupTankTarget does not ask the friendly quest-giver rule")

    orders = read("forever/src/host/TbOrders.cpp")
    pull_unit = body(orders, "bool CheckPullUnit(Player* bot, ObjectGuid guid,", "\n}\n")
    check("bool fromRun" in pull_unit, "CheckPullUnit does not receive the order provenance")
    check("ai::AttackersValue::FriendlyQuestGiverBlocked(target, bot, !fromRun)" in pull_unit,
          "CheckPullUnit does not ask the pure rule with the order provenance")
    check("ai::AttackersValue::IsValid(target, bot, nullptr, false, true, true)" in pull_unit,
          "CheckPullUnit does not keep the other attack refusals")
    check("if (questGiverBlocked || !valid)" in pull_unit,
          "CheckPullUnit does not combine the rule with the other refusals")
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
    check("playerOrdered && AttackersValue::FriendlyQuestGiverBlocked(target, bot)" in execute,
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
