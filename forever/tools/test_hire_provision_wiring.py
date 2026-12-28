#!/usr/bin/env python3
"""Wiring pins for the hire provisioner (forever/src/host/hire, package P2).

The pure decisions are forever/tools/test_hire_provision_pure.cpp; this file pins
the seams that make them reachable: the slice-only build, the world tick, the
`.bot hire` verb, the add-on verb/caps and the roster exclusion.
"""
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
SRC = ROOT / "forever" / "src"
HOST = SRC / "host"


def read(path):
    return Path(path).read_text()


class HireProvisionWiring(unittest.TestCase):
    def setUp(self):
        self.cmake = read(ROOT / "CMakeLists.txt")
        self.scripts = read(SRC / "TbScripts.cpp")
        self.cmd = read(HOST / "player" / "TbPlayerCmd.cpp")
        self.addon_verbs = read(HOST / "TbAddonVerbs.cpp")
        self.addon_info = read(HOST / "TbAddonInfo.cpp")
        self.roster = read(HOST / "TbAddonRoster.cpp")
        self.provision = read(HOST / "hire" / "TbHireProvision.cpp")
        self.pure = read(HOST / "hire" / "TbHireProvisionPure.h")

    def test_built_only_with_the_engine(self):
        off = self.cmake.split("if(NOT TORTOISEBOTS_SLICE1)", 1)[1].split("else()", 1)[0]
        self.assertIn('REGEX "/forever/src/host/hire/[^/]*\\\\.cpp$"', off)
        # The pure header pulls no host code, except the core-free tier catalog (TbHireTiersPure.h: std and runtime/ only).
        host_includes = [l.strip() for l in self.pure.splitlines() if l.lstrip().startswith("#include") and "host/" in l]
        self.assertEqual(host_includes, ['#include "host/hire/TbHireTiersPure.h"'])
        tiers = read(HOST / "hire" / "TbHireTiersPure.h")
        self.assertNotIn("host/", "\n".join(l for l in tiers.splitlines() if l.lstrip().startswith("#include")))

    def test_fee_formula_is_the_shared_one(self):
        self.assertIn("runtime/HireCost.cpp", self.cmake)
        self.assertIn("HireCost::ForNextHire", self.pure)
        self.assertIn("HireCostAtTier", self.pure)

    def test_world_tick_runs_the_provisioner(self):
        self.assertIn('#include "host/hire/TbHire.h"', self.scripts)
        self.assertIn('#include "host/hire/TbHireProvision.h"', self.scripts)
        self.assertIn("TortoiseBots::hire::Update(diff);", self.scripts)
        # The caps need the engine config, so they are advertised after LoadEngineConfig.
        self.assertIn("TortoiseBots::hire::AdvertiseAddonCaps();", self.scripts)
        startup = self.scripts.split("void OnWorldInitialized() override", 1)[1]
        self.assertLess(startup.index("LoadEngineConfig("), startup.index("TortoiseBots::hire::AdvertiseAddonCaps();"))

    def test_bot_hire_and_dismiss(self):
        self.assertIn('if (verb == "hire")', self.cmd)
        self.assertIn("hire::Hire(player, selection, nullptr)", self.cmd)
        self.assertIn("hire::ParseHireCommand(", self.cmd)
        self.assertIn("HireLifecycle::Instance().DismissNow(", self.cmd)

    def test_addon_verb_and_caps(self):
        self.assertIn('addon::RegisterVerb("hire", &HandleHire);', self.addon_verbs)
        self.assertIn('RunVerb("hire", requester, args)', self.addon_verbs)
        self.assertIn('addon::AdvertiseCap("hiring")', self.provision)
        self.assertIn('addon::AdvertiseCap("hire-anywhere")', self.provision)
        self.assertIn("for (std::string const& line : hire::FeatureLines())", self.addon_info)
        for feature in ["hiring", "hire-max", "hire-pvp", "hire-anywhere", "hire-tier"]:
            self.assertIn(f'FeatureLine("{feature}"', self.provision)

    def test_hires_are_not_roster_rows(self):
        body = self.roster.split("void HandleRoster(Player* requester", 1)[1]
        self.assertIn("HireLifecycle::Instance().IsHired(bot->GetGUID())", body)
        # BOTSTATE still covers every visible bot: the hire stays a bot target.
        self.assertIn("std::vector<Player*> const bots = VisibleBots(requester, caller, scope);", body)

    def test_contract_functions_implemented(self):
        for function in ["bool Enabled()", "bool HireAnywhere()", "uint32_t QuoteFee(",
                         "Outcome Hire(Player* hirer", "void Update(uint32_t diff)"]:
            self.assertIn(function, self.provision)
        self.assertIn('#include "host/hire/TbHireAccounts.h"', self.provision)
        self.assertIn("HireLifecycle::Instance().Claim(", self.provision)
        self.assertIn("HireLifecycle::Instance().SetGearTier(", self.provision)
        self.assertIn("HireLifecycle::Instance().MarkGrouped(", self.provision)
        self.assertIn("HighestUnlockedTier(hirer)", self.provision)
        self.assertIn("EquipTierSet(bot, pending.gearTier, pending.specIndex, variety)", self.provision)

    def test_single_hire_requires_leader_and_counts_mustering_seats(self):
        self.assertIn("facts.hirerLeadsGroup = !group || group->IsLeader(hirer->GetGUID());", self.provision)
        self.assertNotIn("selection.raidSlot || !group", self.provision)
        self.assertIn("uint32_t const partyMembers = group ? group->GetMembersCount() : 1;", self.provision)
        self.assertIn("uint32_t const mustering = MusteringNotInGroup(hirer, group);", self.provision)
        self.assertIn("facts.groupMembers = HireRoomMembers(group != nullptr, partyMembers, mustering);",
            self.provision)
        self.assertIn("facts.groupLimit = HireSeatLimit(selection.raidSlot || (group && group->isRaidGroup()));",
            self.provision)
        room = self.pure.split("inline uint32_t HireRoomMembers(", 1)[1].split("\n}", 1)[0]
        self.assertNotIn("raidSlot", room)
        self.assertNotIn("return 0;", room)
        self.assertIn("+ musteringNotInGroup", room)
        limit = self.pure.split("inline uint32_t HireSeatLimit(", 1)[1].split("\n}", 1)[0]
        self.assertIn("groupIsRaid ? kHireRaidMaxCompanions + 1 : 5", limit)
        self.assertIn("facts.groupMembers >= facts.groupLimit", self.pure)
        self.assertIn('case hire::Status::NotLeader: return "not-leader";', self.cmd)

    def test_provision_gives_the_bags_first(self):
        i = self.provision.index("bool Provision(Player* bot, Pending const& pending)")
        provision = self.provision[i:self.provision.index("void SendParty", i)]
        self.assertIn('poolbags::Sync(bot, "hire");', provision)
        self.assertIn("sPlayerbotAIConfig.hireBagsByLevel", provision)
        # With the key off too: the level's own bag pass waits for the bot's next think, after the kit.
        self.assertNotRegex(provision, r'if \([^\n]*hireBagsByLevel\)\s+poolbags::Sync\(bot, "hire"\);')
        self.assertLess(provision.index("GiveLevel(pending.level)"), provision.index('poolbags::Sync(bot, "hire");'))
        self.assertLess(provision.index('poolbags::Sync(bot, "hire");'), provision.index("SetGearForTarget"))
        self.assertLess(provision.index('poolbags::Sync(bot, "hire");'), provision.index("fieldkit::Stock(bot);"))
        # A hunter's quiver or pouch is chosen after the gear gave him his weapon, before the field kit.
        self.assertIn('poolbags::Sync(bot, "hire-ammo");', provision)
        self.assertGreater(provision.index('poolbags::Sync(bot, "hire-ammo");'), provision.index("EquipTierSet("))
        self.assertLess(provision.index('poolbags::Sync(bot, "hire-ammo");'), provision.index("fieldkit::Stock(bot);"))

    def test_provision_binds_everything_it_gave(self):
        i = self.provision.index("bool Provision(Player* bot, Pending const& pending)")
        provision = self.provision[i:self.provision.index("void SendParty", i)]
        self.assertIn("poolbags::BindHireInventory(bot);", provision)
        # Whatever the bag key says: the call is not under the key.
        self.assertNotIn("hireBagsByLevel)\n        poolbags::BindHireInventory", provision)
        self.assertGreater(provision.index("poolbags::BindHireInventory(bot);"), provision.index("fieldkit::Stock(bot);"))
        self.assertLess(provision.index("poolbags::BindHireInventory(bot);"), provision.index("bot->SaveToDB();"))
        host = read(HOST / "TbPoolBags.cpp")
        binder = host[host.index("void BindOne("):host.index("bool HireItemMayLeave(")]
        self.assertIn("SetBinding(true)", binder)
        self.assertIn("SetState(ITEM_CHANGED, bot)", binder)
        self.assertIn("bag->GetItemByPos(i)", binder)   # the stacks inside the bags too
        self.assertIn("IsHired(bot->GetGUID())", binder)

    def test_hire_and_restock_use_the_guarded_field_kit_before_saving(self):
        lifecycle = read(HOST / "hire" / "TbHireLifecycle.cpp")
        for source, signature in ((self.provision, "bool Provision("), (lifecycle, "void HireLifecycle::SweepRestock(")):
            body = source.split(signature, 1)[1].split("\n}", 1)[0]
            self.assertLess(body.index("fieldkit::Stock(bot);"), body.index("bot->SaveToDB();"))

        kit = read(HOST / "TbFieldKit.cpp")
        grant = kit.split("std::uint32_t Grant(", 1)[1].split("\n}", 1)[0]
        self.assertIn("slot.kind == KitKind::Thrown && HireLifecycle::Instance().IsHired(bot->GetGUID())", grant)
        self.assertLess(grant.index("freeammo::GiveStarterThrown("), grant.index("StoreNewItemInBestSlots("))

    def test_role_tree_is_not_a_lasting_forced_tab(self):
        """A role with no spec gives the talent sync a starting tree, never a forced spec tab the kit would read."""
        raid = read(HOST / "hire" / "TbHireRaid.cpp")
        talents = read(HOST / "TbTalents.cpp")
        # Only a typed role word or a raid slot asks for the role's tree; a bare class keeps the talent sync's own pick.
        self.assertIn("selection.roleGiven = parse.roleWordGiven;", self.cmd)
        self.assertIn("selection.roleGiven = true;", raid)
        self.assertIn("slot.specIndex >= 0 ? slot.specIndex : DefaultHireSpecIndex(slot.classId, slot.role)", raid)
        # Hire() keeps only the explicit or kept row as a forced tab; the role's row is picked at creation, by the guid.
        self.assertIn("int const specTab = SpecTabForIndex(classId, selection.specIndex);", self.provision)
        create = self.provision.split("bool StepCreate(Pending& pending)", 1)[1].split("\n}\n", 1)[0]
        forced = create.index("SetPlayerForcedSpecTab(guid, static_cast<int8>(pending.specTab));")
        pick = create.index("RoleHireSpecIndex(pending.classId, pending.role,")
        self.assertLess(forced, pick)
        self.assertIn("else if (pending.roleGiven)", create[forced:pick])
        self.assertIn("talents::SetRoleTree(guid.GetCounter(), tab);", create[pick:])
        self.assertNotIn("SetPlayerForcedSpecTab", create[pick:])
        self.assertNotIn("ClearPlayerForcedSpecTab", self.provision)
        # The sync spends into the role tree until a point sits there, then forgets it; it reads no other store for it.
        apply = talents.split("TalentsReport ApplyTalents(", 1)[1].split("\n}\n", 1)[0]
        self.assertIn("int const roleTree = RoleTree(bot->GetGUID().GetCounter());", apply)
        self.assertIn("SpendForcedTab(forced, roleTree, report.tabCounts[0], report.tabCounts[1], report.tabCounts[2])", apply)
        self.assertIn("RoleTreeDone(forced, roleTree,", apply)
        self.assertLess(apply.index("UpdateTraitConfig("), apply.index("RoleTreeDone("))
        # The kit reads the forced spec tab only, never the role tree.
        factory = read(SRC / "slice" / "SliceAiFactory.cpp")
        self.assertNotIn("RoleTree", factory)


class RecruiterTextTest(unittest.TestCase):
    def test_the_refusal_says_to_talk_to_the_recruiter(self):
        pure = (Path(__file__).resolve().parents[2] / "forever/src/host/hire/TbHireProvisionPure.h").read_text()
        self.assertIn("talk to a <Mercenary Hire> recruiter (in inns) and choose your companion there.", pure)


if __name__ == "__main__":
    unittest.main()
