"""Check sender identity from receipt through dispatch and the ranged weapon cache."""

import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
AI = ROOT / "ai/playerbot"
STRATEGY = AI / "strategy"


def function(path, signature):
    source = path.read_text()
    start = source.index(signature)
    return source[start:source.index("\n}\n", start)]


class EventSenderWiring(unittest.TestCase):
    def assert_guard_before(self, code, guard, earlier, later):
        match = re.search(guard, code)
        self.assertIsNotNone(match, guard)
        self.assertLess(code.index(earlier), match.start())
        self.assertLess(match.end(), code.index(later))

    def test_chat_queue_checks_sender_before_handoff(self):
        commands = function(AI / "PlayerbotAI.cpp", "void PlayerbotAI::HandleCommands()")
        guard = r"if \(!ownerGuid.IsEmpty\(\) && !owner\)\s+continue;"
        for handoff in ("DoSpecificAction(", "helper.ParseChatCommand("):
            with self.subTest(handoff=handoff):
                self.assert_guard_before(commands, guard, "holder.GetOwnerGuid()", handoff)

    def test_trigger_drops_order_after_sender_leaves(self):
        for path in ("Trigger.h", "triggers/ChatCommandTrigger.h", "triggers/WorldPacketTrigger.h"):
            with self.subTest(trigger=path):
                code = (STRATEGY / path).read_text()
                self.assertNotRegex(code, r"Player\*\s+owner\s*(?:;|= nullptr;)")
        force = function(STRATEGY / "Trigger.cpp", "void Trigger::ExternalEventForce(")
        self.assertIn("ownerGuid = owner ? owner->GetGUID() : ObjectGuid::Empty;", force)
        chat = (STRATEGY / "triggers/ChatCommandTrigger.h").read_text()
        self.assertIn("ExternalEventForce(std::move(param), owner);", chat)
        self.assertIn("return Event(getName(), param, ownerGuid);", chat)
        packet = (STRATEGY / "triggers/WorldPacketTrigger.h").read_text()
        self.assertIn("pendingEvent = Event(getName(), packet, owner);", packet)
        self.assertIn("return pendingEvent;", packet)
        triggers = function(STRATEGY / "Engine.cpp", "void Engine::ProcessTriggers(")
        self.assert_guard_before(triggers, r"if \(!event \|\| event\.IsOwnerGone\(\)\)\s+continue;",
                                 "trigger->Check()", "MultiplyAndPush(node->getHandlers()")
        self.assertIn("if (!checkedAll)\n            aiObjectContext->ResetExternalTriggers();", triggers)

    def test_reaction_checks_again_at_start_and_keeps_a_local_event(self):
        reaction = STRATEGY / "ReactionEngine.cpp"
        find = function(reaction, "bool ReactionEngine::FindReaction(")
        self.assert_guard_before(find, r"if \(reactionEvent\.IsOwnerGone\(\)\)\s+continue;",
                                 "const Event reactionEvent = reactionItem->getEvent();", "InitializeAction(reactionNode)")
        code = function(reaction, "bool ReactionEngine::StartReaction()")
        self.assert_guard_before(code, r"if \(event\.IsOwnerGone\(\)\)\s+return false;",
                                 "Event event = incomingReaction.GetEvent();", "ListenAndExecute(reactionAction, event)")
        self.assertIn("incomingReaction.Reset();", code)
        self.assertIn("ongoingReaction.SetEvent(event);", code)
        header = (STRATEGY / "ReactionEngine.h").read_text()
        self.assertRegex(header, r"void Reset\(\) \{[^}]*event = Event\(\);")

    def test_retry_checks_the_copied_sender_before_dispatch(self):
        engine = STRATEGY / "Engine.cpp"
        walk = function(engine, "bool Engine::DoNextAction(")
        self.assert_guard_before(walk, r"if \(event\.IsOwnerGone\(\)\)\s+continue;",
                                 "NodeCheck check(actionNode);", "Action* action = InitializeAction(actionNode);")
        self.assertIn("PushAgain(actionNode, relevance + 0.01, event);", walk)
        retry = function(engine, "void Engine::PushAgain(")
        self.assertIn('MultiplyAndPush(nextAction, relevance, true, event, "again");', retry)
        explicit = function(AI / "PlayerbotAI.cpp", "bool PlayerbotAI::DoSpecificAction(")
        self.assert_guard_before(explicit, r"if \(!requester && event\.HasOwner\(\)\)\s+return false;",
                                 "event.getOwner()", "engine->ExecuteAction(name, event)")

    def test_senderless_event_remains_valid(self):
        header = (STRATEGY / "Event.h").read_text()
        self.assertIn("return !ownerGuid.IsEmpty();", header)
        self.assertIn("return HasOwner() && !getOwner();", header)
        lookup = function(STRATEGY / "Event.cpp", "Player* Event::getOwner()")
        self.assertIn("return HasOwner() ? ObjectAccessor::FindConnectedPlayer(ownerGuid) : nullptr;", lookup)

    def test_two_orders_keep_their_own_senders(self):
        commands = function(AI / "PlayerbotAI.cpp", "void PlayerbotAI::HandleCommands()")
        self.assertLess(commands.index("while (!chatCommands.empty())"), commands.index("holder.GetOwnerGuid()"))
        self.assertLess(commands.index("holder.GetOwnerGuid()"), commands.index("FindConnectedPlayer(ownerGuid)"))
        header = (STRATEGY / "Event.h").read_text()
        self.assertIn("ObjectGuid ownerGuid;", header)
        self.assertIn("ownerGuid(other.ownerGuid)", header)
        self.assertIn("ownerGuid = other.ownerGuid;", header)
        source = (STRATEGY / "Event.cpp").read_text()
        self.assertEqual(source.count("ownerGuid(owner ? owner->GetGUID() : ObjectGuid::Empty)"), 3)

    def test_ranged_weapon_replacement_checks_both_item_keys(self):
        header = (STRATEGY / "actions/GenericSpellActions.h").read_text()
        self.assertNotIn("const Item* rangedWeapon;", header)
        source = STRATEGY / "actions/GenericSpellActions.cpp"
        update = function(source, "Item const* CastShootAction::UpdateWeaponInfo()")
        self.assertIn("equippedWeapon->GetGUID()", update)
        self.assertIn("equippedWeapon->GetEntry()", update)
        self.assertIn("weaponGuid != rangedWeaponGuid || weaponEntry != rangedWeaponEntry", update)
        for signature in ("bool CastShootAction::isPossible()", "bool CastShootAction::Execute("):
            code = function(source, signature)
            self.assertIn("Item const* rangedWeapon = UpdateWeaponInfo();", code)
            self.assertIn("!rangedWeapon->IsBroken()", code)


if __name__ == "__main__":
    unittest.main()
