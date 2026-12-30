#!/usr/bin/env python3
"""Wiring pins for the hired/pool ammo refill in a player-led party (runtime/PartyAmmoPolicy.h,
forever/src/host/TbPartyAmmo.cpp). The rules are the pure policy test's (tools/test_party_ammo_policy.cpp); these
pins prove the host gives only through the run-item guard, skips runs, wires the per-bot tick and takes the
ammunition back when a hire ends.

Run: python3 -m unittest forever/tools/test_party_ammo_wiring.py
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
HOST = ROOT / "forever" / "src" / "host"
HOST_CPP = HOST / "TbPartyAmmo.cpp"
POLICY = ROOT / "runtime" / "PartyAmmoPolicy.h"
REGISTRY = ROOT / "runtime" / "RunGivenItemRegistry.h"
MGR = ROOT / "forever" / "src" / "TbBotMgr.cpp"
HIRE = HOST / "hire" / "TbHireLifecycle.cpp"
GIVE_H = HOST / "run" / "TbRunGiveItems.h"
GIVE_CPP = HOST / "run" / "TbRunGiveItems.cpp"


def code(path):
    return re.sub(r"//[^\n]*", "", path.read_text())


def body(source, signature_regex):
    m = re.search(signature_regex, source)
    assert m, f"not found: {signature_regex}"
    start = source.index("{", m.end())
    depth = 0
    for i in range(start, len(source)):
        if source[i] == "{":
            depth += 1
        elif source[i] == "}":
            depth -= 1
            if depth == 0:
                return source[start:i + 1]
    raise AssertionError("unbalanced braces")


class PartyAmmoWiring(unittest.TestCase):
    def test_host_gives_only_through_the_run_item_guard(self):
        src = code(HOST_CPP)
        self.assertIn("RunGivenItems::Kind::Ammo", src)
        self.assertIn("GiveRunItem(", src)
        for banned in ("StoreNewItem(", "StoreNewItemInBestSlots(", "EquipNewItem(", "Item::CreateItem("):
            self.assertNotIn(banned, src, f"TbPartyAmmo.cpp must not create unguarded items ({banned})")
        self.assertIn("sPlayerbotAIConfig.dungeonRunAmmoRefill", src)
        self.assertIn("BotInLiveRun(bot)", src)
        self.assertIn("MemberInCombat(", src)
        self.assertIn("Decide(", src)
        self.assertIn("MayHoldFreeAmmo(", src)

    def test_own_character_gets_the_one_party_chat_line(self):
        src = code(HOST_CPP)
        policy = code(POLICY)
        # The host says the sentence of the weapon's own kind; the policy sends a thrown weapon no notice at all.
        self.assertIn("SayToParty(NoticeText(choice.kind))", src)
        self.assertNotIn("I am low on", src)
        self.assertEqual(policy.count('"I am low on arrows"'), 1)
        self.assertEqual(policy.count('"I am low on bullets"'), 1)
        self.assertIn("return NoticeText(f.kind) ? Action::Notice : Action::None;", policy)
        self.assertIn("kNoticeCooldownMs = 10 * 60 * 1000", policy)

    def test_every_bot_think_tick_refills(self):
        mgr = code(MGR)
        self.assertIn('#include "host/TbPartyAmmo.h"', mgr)
        think = body(mgr, r"void BotMgr::Think\(Bot& bot, Player\* me\)")
        self.assertIn("partyammo::Tick(me);", think)

    def test_a_hire_end_takes_the_ammunition_back(self):
        hire = code(HIRE)
        self.assertIn('#include "host/TbPartyAmmo.h"', hire)
        dismiss = body(hire, r"bool HireLifecycle::Dismiss\(HiredRecord const& record")
        self.assertIn("partyammo::ReleaseHire(record.botGuid);", dismiss)
        self.assertLess(dismiss.index("partyammo::ReleaseHire(record.botGuid);"), dismiss.index("Logout("))
        src = code(HOST_CPP)
        release = body(src, r"void ReleaseHire\(ObjectGuid botGuid\)")
        self.assertIn("RunGivenItems::TakeBack(0, botGuid.GetCounter(), &kind)", release)
        self.assertIn("SweepRunItems()", release)

    def test_registry_has_the_ammo_kind_and_barred_leaves_it_usable(self):
        registry = code(REGISTRY)
        self.assertIn("Ammo", registry)
        barred = body(registry, r"inline bool Barred\(std::uint64_t itemGuidLow, std::uint64_t bot\)")
        self.assertIn("IsFreeAmmoKind", barred)
        give_header = code(GIVE_H)
        self.assertIn("GiveRunItem(Player* bot", give_header)

    def test_the_guard_can_give_at_a_slot_and_without_the_loot_mark_for_a_thrown_weapon(self):
        give = code(GIVE_CPP)
        fn = body(give, r"uint64 GiveRunItem\(Player\* bot")
        self.assertIn("wantedPos", fn)
        self.assertIn("withLootMark", fn)
        self.assertIn("given->m_lootGenerated = true;", fn)
        sweep = body(give, r"void SweepRunItems\(\)")
        self.assertIn("IsFreeAmmoKind", sweep)
        self.assertIn("kFreeAmmoSweepMs", sweep)
        self.assertIn("DirtyBots()", sweep)

    def test_party_review_rules_are_wired(self):
        src = code(HOST_CPP)
        self.assertIn("RunGivenItems::GuidsOfBot", src)
        self.assertIn("ObjectAccessor::FindConnectedPlayer(guid)", src)
        self.assertIn("RealPlayerWithinGrace(it->second, now)", src)
        self.assertIn("bool const takeBack = !inCombat && (!mayHold || ownerChanged);", src)
        self.assertIn("ItemSearchLocation::Default", body(src, r"bool HasThrownWeapon\("))
        fill = body(src, r"std::uint32_t FillProjectiles\(")
        self.assertIn("UsableRounds(bot, projectileSubclass) < kRefillBelow", fill)
        self.assertIn("FillGuardedBags(bot, ammoId)", fill)
        self.assertIn("FillGuardedBags(bot, ammoId)", fill[fill.index("UsableRounds(bot, projectileSubclass) < kRefillBelow"):])
        tick = body(src, r"void Tick\(Player\* bot\)")
        self.assertIn("PartyOwners()", tick)
        self.assertIn("ownerChanged", tick)
        self.assertIn("run::OwnerBeforeRun(guid)", tick)
        self.assertIn("facts.inBattleground = bot->InBattleground()", tick)
        self.assertIn("bool Serves(Player* bot)", src)
        policy = code(POLICY)
        self.assertIn("inBattleground", policy)
        self.assertIn("f.inBattleground", policy)


if __name__ == "__main__":
    unittest.main()
