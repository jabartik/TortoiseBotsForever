#!/usr/bin/env python3
"""Wiring checks for the A-F action crash-hunt repairs."""
import pathlib
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
ACTIONS = ROOT / "ai" / "playerbot" / "strategy" / "actions"


def function(text, signature):
    """The text of the function whose definition line contains `signature`."""
    start = text.index(signature)
    brace = text.index("{", start)
    depth = 0
    for i in range(brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError(signature)


class HuntActionsAWiring(unittest.TestCase):
    def test_report_travel_target_initializes_its_optional_old_destination(self):
        body = function((ACTIONS / "ChooseTravelTargetAction.cpp").read_text(),
                        "void ChooseTravelTargetAction::ReportTravelTarget")
        self.assertIn("TravelDestination* oldDestination = nullptr;", body)
        self.assertIn("if (!oldDestination ||", body)

    def test_debug_area_checks_the_missing_area_before_reading_it(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleArea")
        self.assertIn("AreaTableEntry const* area = point.GetArea();", body)
        self.assertIn("if (!area)\n        return false;", body)
        self.assertLess(body.index("if (!area)"), body.index("area->FactionGroupMask"))

    def test_debug_npc_checks_the_missing_area_before_reading_it(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleNPC")
        self.assertIn("AreaTableEntry const* area = guidP.GetArea();", body)
        self.assertIn("if (!area)\n        return false;", body)
        self.assertLess(body.index("if (!area)"), body.index("area->AreaName"))
        self.assertNotIn("guidP.GetArea()->", body)

    def test_debug_go_checks_the_missing_gameobject_template(self):
        body = function((ACTIONS / "DebugMiscCommands.cpp").read_text(),
                        "bool DebugAction::HandleGO")
        self.assertIn("GameObjectTemplate const* goTemplate = guidP.GetGameObjectTemplate();", body)
        self.assertIn("if (!goTemplate)\n        return false;", body)
        self.assertLess(body.index("if (!goTemplate)"), body.index("goTemplate->entry"))
        self.assertNotIn("guidP.GetGameObjectTemplate()->", body)

    def test_focus_travel_target_parses_each_qualifier_without_throwing(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        body = function(source, "bool FocusTravelTargetAction::Execute")
        self.assertNotIn("stoi(text)", body)
        self.assertIn("ParseSigned(qualifier, questId)", body)
        self.assertIn('#include "playerbot/ChatLinkScan.h"', source)

    def test_focus_travel_target_keeps_choice_for_an_unusable_number(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        body = function(source, "bool FocusTravelTargetAction::Execute")
        self.assertIn("ParseSigned(qualifier, questId) && questId > 0", body)
        guard = body.index("if (unusable)")
        stored = body.index('SET_AI_VALUE(focusQuestTravelList, "focus travel target", questIds)')
        self.assertLess(guard, stored)
        blocked = body[guard:stored]
        self.assertIn("I cannot read that quest number; my choice stays as it is.", blocked)
        self.assertIn("return false;", blocked)
        self.assertIn('out << "I will now do all quests.";', body[stored:])

    def test_focus_rejects_partial_numbers_and_oversized_links(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        body = function(source, "bool FocusTravelTargetAction::Execute")
        self.assertNotIn("isValidNumberString", body)
        self.assertIn("ParseUnsigned(", body)
        self.assertRegex(body, r"if \(unusable\)\s+\{\s+ai->TellPlayerNoFacing")


class FocusTravelPlay(unittest.TestCase):
    def test_bad_quest_orders_leave_focus_and_travel_alone(self):
        source = (ACTIONS / "ChooseTravelTargetAction.cpp").read_text()
        action = function(source, "bool FocusTravelTargetAction::Execute")
        chat = (ACTIONS.parents[1] / "ChatHelper.cpp").read_text()
        quest_links = function(chat, "std::set<uint32> ChatHelper::ExtractAllQuestIds")
        named_context = (ACTIONS.parent / "NamedObjectContext.h").read_text()
        qualifiers = named_context.split("static std::vector<std::string> getMultiQualifiers", 1)[1]
        qualifiers = qualifiers.split("static bool isValidNumberString", 1)[0]
        check_number = function(named_context, "static bool isValidNumberString")
        setup = r"""
#include "ai/playerbot/ChatLinkScan.h"
#include <cassert>
#include <cctype>
#include <regex>
#include <set>
#include <sstream>
using uint32 = std::uint32_t;
using int32 = std::int32_t;
struct Player {};
struct Quest {};
struct Event {
    std::string text;
    Player* GetOwner() { return nullptr; }
    std::string GetParam() { return text; }
};
struct TravelTarget {
    unsigned expiry = 5000;
    void SetExpireIn(unsigned ms) { expiry = ms; }
};
struct ChatHelper {
    static std::string formatQuest(Quest const*) { return {}; }
    static std::set<uint32> ExtractAllQuestIds(std::string const&);
};
struct ObjectMgr { Quest const* GetQuestTemplate(uint32) { return nullptr; } } objects;
auto* sObjectMgr = &objects;
enum class PlayerbotSecurityLevel { PLAYERBOT_SECURITY_ALLOW_ALL };
enum class BotState { BOT_STATE_NON_COMBAT };
struct AI {
    std::string reply;
    void TellPlayerNoFacing(Player*, std::string const& line, PlayerbotSecurityLevel, bool) { reply = line; }
    bool HasStrategy(char const*, BotState) { return true; }
    void TellError(Player*, char const*) { assert(false); }
};
#define AI_VALUE(type, name) Read<type>()
#define SET_AI_VALUE(type, name, value) selected = value
using focusQuestTravelList = std::set<uint32>;
struct FocusTravelTargetAction {
    AI brain;
    AI* ai = &brain;
    focusQuestTravelList selected{7};
    TravelTarget target;
    Player* GetMaster() { return nullptr; }
    template<typename T> T Read();
    bool Execute(Event&);
};
template<> focusQuestTravelList FocusTravelTargetAction::Read() { return selected; }
template<> TravelTarget* FocusTravelTargetAction::Read() { return &target; }
"""
        cases = r"""
int main()
{
    FocusTravelTargetAction action;
    for (auto text : {"42x", "42,42x", "|Hquest:4294967296:1|h[Quest]|h",
            "|Hquest:42:1|h[Quest]|h |Hquest:4294967296:1|h[Quest]|h"})
    {
        Event order{text};
        assert(!action.Execute(order));
        assert(action.selected == focusQuestTravelList{7} && action.target.expiry == 5000);
        assert(action.brain.reply == "I cannot read that quest number; my choice stays as it is.");
    }
    Event valid{"|Hquest:42:1|h[Quest]|h"};
    assert(action.Execute(valid));
    assert(action.selected == focusQuestTravelList{42} && action.target.expiry == 1000);
}
"""
        with tempfile.TemporaryDirectory() as tmp:
            exe = pathlib.Path(tmp) / "play"
            code = setup + "\nstruct Qualified { static std::vector<std::string> getMultiQualifiers"
            code += qualifiers + check_number + "\n};\n" + quest_links + "\n" + action + cases
            built = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), "-x", "c++", "-", "-o", str(exe)],
                                   input=code, capture_output=True, text=True, timeout=60)
            self.assertEqual(built.returncode, 0, built.stderr)
            ran = subprocess.run([str(exe)], capture_output=True, text=True, timeout=15)
            self.assertEqual(ran.returncode, 0, ran.stderr)


if __name__ == "__main__":
    unittest.main()
