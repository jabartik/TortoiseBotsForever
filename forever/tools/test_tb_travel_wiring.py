"""Wiring pins for `.tb travel` (pinned travel target, lifecycle, and overrides)."""

from pathlib import Path
import re
import unittest


ROOT = Path(__file__).resolve().parents[2]


def read(rel: str) -> str:
    return (ROOT / rel).read_text(encoding="utf-8")


def function_body(text: str, signature_re: str) -> str:
    match = re.search(signature_re, text)
    assert match is not None, f"signature not found: {signature_re}"
    start = match.end()
    depth = 1
    i = start
    while i < len(text) and depth > 0:
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
        i += 1
    assert depth == 0, f"unclosed braces for {signature_re}"
    return text[start : i - 1]


class TbTravelWiringTests(unittest.TestCase):
    def test_command_registered_and_both_build_modes_covered(self) -> None:
        scripts = read("forever/src/TbScripts.cpp")
        h4_h = read("forever/src/host/TbH4.h")
        h4_cpp = read("forever/src/host/TbH4.cpp")
        self.assertIn('{ "travel", TortoiseBots::h4::HandleTravel', scripts)
        self.assertIn("bool HandleTravel(ChatHandler* handler, Trinity::ChatCommands::Tail args);", h4_h)
        self.assertIn("bool HandleTravel(ChatHandler* handler, Trinity::ChatCommands::Tail tail)", h4_cpp)
        self.assertIn('NotBuilt(handler, args, "travel")', h4_cpp)
        self.assertIn('Rec("travel")', h4_cpp[:h4_cpp.index("void SelfTestRecords") + 3500])

    def test_engine_brain_declares_and_stubs_travel_api(self) -> None:
        brain_h = read("forever/src/host/TbEngineBrain.h")
        brain_cpp = read("forever/src/host/TbEngineBrain.cpp")
        for sym in ("HasPinnedTravelTarget", "StartPinnedTravel", "StopPinnedTravel"):
            self.assertIn(sym, brain_h)
            self.assertGreaterEqual(brain_cpp.count(sym), 2)
        self.assertIn('FinishTbTravel("given-up", "logout")', brain_cpp)
        self.assertIn('FinishTbTravel("given-up", "dead")', brain_cpp)
        self.assertIn('FinishTbTravel("arrived", "")', brain_cpp)
        self.assertIn("if (!travelTarget || travelTarget->IsTbPinned())", brain_cpp)

    def test_pinned_target_guards_all_override_paths(self) -> None:
        tm_h = read("ai/playerbot/TravelMgr.h")
        tm_cpp = read("ai/playerbot/TravelMgr.cpp")
        mtt = read("ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp")
        mov = read("ai/playerbot/strategy/actions/MovementActions.cpp")
        cho = read("ai/playerbot/strategy/actions/ChooseTravelTargetAction.cpp")
        tst = read("ai/playerbot/strategy/generic/TravelStrategy.cpp")
        rpg = read("ai/playerbot/strategy/actions/ChooseRpgTargetAction.cpp")
        atk = read("ai/playerbot/strategy/actions/ChooseTargetActions.cpp")
        tgt = read("ai/playerbot/strategy/values/TargetValue.cpp")
        fol = read("ai/playerbot/strategy/actions/FollowActions.cpp")
        pos = read("ai/playerbot/strategy/actions/PositionAction.cpp")
        sty = read("ai/playerbot/strategy/actions/StayActions.cpp")
        uns = read("ai/playerbot/strategy/actions/UnstuckAction.cpp")
        pai = read("ai/playerbot/PlayerbotAI.cpp")
        mgr = read("forever/src/TbBotMgr.cpp")
        farm = read("forever/src/host/TbHostGuildOrderFarm.cpp")
        dlv = read("forever/src/host/TbHostGuildOrderDeliver.cpp")

        self.assertIn("class TbTravelDestination", tm_h)
        self.assertIn("FinishTbTravel(", tm_h)
        self.assertIn("kTbTravelEventName", tm_cpp)
        self.assertIn("TbTravelAllowsLift", mtt)
        self.assertIn("TbTravelSuppressesRescueTeleport", mtt)
        self.assertIn("!target->IsTbPinned()", mtt)
        self.assertIn("TbTravelSuppressesShortcutTeleport", mov)
        self.assertIn("TbTravelBlocksOtherTravel", cho)
        self.assertIn("TbTravelBlocksOtherTravel", tst)
        self.assertIn("TbTravelBlocksRpg", rpg)
        self.assertIn("TbTravelBlocksOtherTravel", atk)
        self.assertIn("TbTravelSuppressesGroupMovement", tgt)
        self.assertIn("TbTravelSuppressesGroupMovement", fol)
        self.assertIn("TbTravelSuppressesGroupMovement", pos)
        self.assertIn("TbTravelSuppressesGroupMovement", sty)
        self.assertIn('FinishTbTravel("given-up", "unstuck")', uns)
        self.assertIn('FinishTbTravel("given-up", "reset")', pai)
        self.assertIn("HasPinnedTravelTarget(me)", mgr)
        self.assertIn("target->IsTbPinned()", farm)
        self.assertIn("target->IsTbPinned()", dlv)

    def test_docs_cover_tb_travel(self) -> None:
        tb_docs = read("forever/docs/TB-COMMANDS.md")
        adm_docs = read("docs/server/admin-commands.md")
        self.assertIn(".tb travel", tb_docs)
        self.assertIn(".tb travel", adm_docs)

    def test_travel_destination_deletes_safely_through_the_base(self) -> None:
        tm_h = read("ai/playerbot/TravelMgr.h")
        tm_cpp = read("ai/playerbot/TravelMgr.cpp")
        self.assertIn("virtual ~TravelDestination()", tm_h)
        self.assertIn("std::has_virtual_destructor<TravelDestination>::value", tm_cpp)

    def test_pinned_target_clears_the_previous_flight_plan(self) -> None:
        brain_cpp = read("forever/src/host/TbEngineBrain.cpp")
        tm_cpp = read("ai/playerbot/TravelMgr.cpp")
        move_cpp = read("ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp")

        start = function_body(
            brain_cpp,
            r"TbTravelOutcome StartPinnedTravel\(Player\* bot, uint32 mapId, float x, float y, float z\)\s*\{",
        )
        self.assertIn("ai::ClearFlightPlanForBot(pai);", start)
        self.assertLess(start.index("ai::ClearFlightPlanForBot(pai);"), start.index("target->SetTarget(dest"))

        finish = function_body(
            tm_cpp,
            r"void TravelTarget::FinishTbTravel\(char const\* status, char const\* reason\)\s*\{",
        )
        self.assertIn("ai::ClearFlightPlanForBot(ai);", finish)
        self.assertLess(finish.index("tbPinned = false;"), finish.index("ai::ClearFlightPlanForBot(ai);"))

        clear = function_body(tm_cpp, r"void ai::ClearFlightPlanForBot\(PlayerbotAI\* playerBotAI\)\s*\{")
        for key in ("flight from node", "flight to node", "flight board fail node"):
            self.assertIn(key, clear)
        self.assertNotIn("static void ClearFlightPlan(", move_cpp)
        self.assertIn("ai::ClearFlightPlanForBot(ai);", move_cpp)

    def test_clear_flight_plan_null_checks_every_value(self) -> None:
        tm_cpp = read("ai/playerbot/TravelMgr.cpp")
        clear = function_body(tm_cpp, r"void ai::ClearFlightPlanForBot\(PlayerbotAI\* playerBotAI\)\s*\{")
        for key in ("flight from node", "flight to node", "flight board fail node"):
            self.assertRegex(
                clear,
                r'if\s*\(auto\*\s+\w+\s*=\s*context->GetValue<int32>\("manual int", "'
                + re.escape(key)
                + r'"\)\)\s*\n\s*\w+->Set\(0\);',
            )

    def test_travel_policy_refuses_instance_destinations(self) -> None:
        policy = read("ai/playerbot/policy/travel/TbTravelPolicy.h")
        brain = read("forever/src/host/TbEngineBrain.cpp")
        move = read("ai/playerbot/strategy/actions/MoveToTravelTargetAction.cpp")
        self.assertIn("bool instanceDestination = false;", policy)
        self.assertIn("if (in.instanceDestination && !in.sameMap)", policy)
        self.assertIn('"instance", "the destination is inside an instance"', policy)
        start = function_body(
            brain,
            r"TbTravelOutcome StartPinnedTravel\(Player\* bot, uint32 mapId, float x, float y, float z\)\s*\{",
        )
        self.assertIn("in.instanceDestination = targetEntry != nullptr && targetEntry->Instanceable();", start)
        self.assertIn("in.validCoords && (!in.instanceDestination || in.sameMap)", start)
        self.assertLess(start.index("in.instanceDestination ="), start.index("ai::DecideTbTravelStart(in)"))
        useful = function_body(move, r"bool MoveToTravelTargetAction::isUseful\(\)\s*\{")
        self.assertIn("if (TravelBlockedInsideInstance(ai))", useful)
        self.assertIn('TravelTarget* pinned = AI_VALUE(TravelTarget*, "travel target");', useful)
        self.assertIn("if (!pinned || !pinned->IsTbPinned())", useful)


if __name__ == "__main__":
    unittest.main()
