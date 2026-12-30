#!/usr/bin/env python3
"""Wiring pins for the free-bot life layer (TBF #147, package D).

Packages A (rpg brain), B (quest values) and C (town verbs) compiled the sources and the compat pair, but their rows only
fire when the slice registers the keys they read, a free bot receives the `rpg` strategy and the config the new files
read is shipped. This package owns the generated files, so the pins:

  * the eleven life sources stay on the slice list the Forever build reads;
  * every rpg, quest and town key stays in slice_gen_context.py and the generated SliceAiObjectContext.cpp registers it
    with the full build's own creator; slice_registry_check.py (a) is empty and no life key is left in (b);
  * the free kit array is unchanged and the factory adds `rpg` only under AiPlayerbot.AutoDoQuests (the full build's gate);
  * the four config keys the rpg files read ship with the defaults the code has, and the generated config is current;
  * the #146 trainer stand-ins are gone from the link stubs and A's three stubs answer "nothing there".

Run: python3 -m unittest forever/tools/test_w4_life_wiring.py
"""
import os
import re
import subprocess
import sys
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import slice_registry_check as chk  # noqa: E402
import slice_gen_context as gen  # noqa: E402

ROOT = chk.ROOT
LIST = "forever/SLICE-W4.txt"
STUBS = "forever/src/slice/SliceLinkStubs.cpp"
KIT = "ai/playerbot/policy/world/FreeKitPolicy.h"
KIT_TEST = "forever/tools/test_free_kit_policy.cpp"
FACTORY = "forever/src/slice/SliceAiFactory.cpp"
CONF = "forever/conf/aiplayerbot.conf.dist"

SOURCES = (
    "ai/playerbot/strategy/actions/RpgAction.cpp",
    "ai/playerbot/strategy/actions/RpgSubActions.cpp",
    "ai/playerbot/strategy/actions/ChooseRpgTargetAction.cpp",
    "ai/playerbot/strategy/actions/MoveToRpgTargetAction.cpp",
    "ai/playerbot/strategy/generic/RpgStrategy.cpp",
    "ai/playerbot/strategy/values/PossibleRpgTargetsValue.cpp",
    "ai/playerbot/strategy/triggers/RpgTriggers.cpp",
    "ai/playerbot/strategy/values/QuestValues.cpp",
    "ai/playerbot/strategy/values/VendorValues.cpp",
    "ai/playerbot/strategy/actions/DestroyItemAction.cpp",
    "ai/playerbot/strategy/actions/ServiceNearbyNpcAction.cpp",
)

# The town role-play step's own sources (the cast and craft actions live in CastCustomSpellAction.cpp on the list).
ROLEPLAY_SOURCES = (
    "ai/playerbot/strategy/actions/GossipHelloAction.cpp",
    "ai/playerbot/strategy/values/CraftValues.cpp",
)

# (kind, key): every key the compiled life rows need, in the full build's kind.
KEYS = [
    ("strategy", "rpg"),
    ("strategy", "rpg quest"),
    ("strategy", "rpg vendor"),
    ("strategy", "rpg explore"),
    ("strategy", "rpg maintenance"),
    ("action", "rpg"),
    ("action", "choose rpg target"),
    ("action", "move to rpg target"),
    ("action", "service nearby npc"),
    ("action", "rpg stay"),
    ("action", "rpg work"),
    ("action", "rpg emote"),
    ("action", "rpg cancel"),
    ("action", "rpg use"),
    ("action", "rpg item"),
    ("action", "rpg start quest"),
    ("action", "rpg end quest"),
    ("action", "rpg sell"),
    ("action", "rpg buy"),
    ("action", "rpg repair"),
    ("action", "rpg train"),
    ("action", "rpg camp"),
    ("trigger", "rpg camp"),
    ("trigger", "no rpg target"),
    ("trigger", "far from rpg target"),
    ("trigger", "rpg"),
    ("trigger", "rpg wander"),
    ("trigger", "rpg start quest"),
    ("trigger", "rpg end quest"),
    ("trigger", "rpg sell"),
    ("trigger", "rpg buy"),
    ("trigger", "rpg repair"),
    ("trigger", "rpg train"),
    ("trigger", "rpg use"),
    ("trigger", "rpg quest use"),
    ("trigger", "rpg item"),
    ("value", "possible rpg targets"),
    ("value", "next rpg action"),
    ("value", "can fight equal"),
    ("value", "following party"),
    ("value", "free quest log slots"),
    ("value", "has rewardable finished quest"),
    ("value", "dialog status"),
    ("value", "dialog status quest"),
    ("value", "can accept quest npc"),
    ("value", "can accept quest low level npc"),
    ("value", "need quest reward"),
    ("value", "can turn in quest npc"),
    ("value", "can repeat quest npc"),
    ("value", "need quest objective"),
    ("value", "can use item on"),
    ("value", "need for quest"),
    ("value", "has nearby quest taker"),
    ("action", "smart destroy item"),
    ("trigger", "quest log nearly full"),
    ("value", "can sell"),
    ("value", "can buy"),
    ("value", "can repair"),
    ("value", "should repair"),
    ("value", "should sell"),
    ("value", "can get mail"),
    ("value", "vendor has useful item"),
    ("value", "nearby service target"),
    ("value", "should service nearby npc"),
    ("value", "nearby service fail parks"),
    ("action", "rpg ah sell"),
    ("action", "rpg ah buy"),
    ("action", "rpg get mail"),
    ("trigger", "rpg ah sell"),
    ("trigger", "rpg ah buy"),
    ("trigger", "rpg get mail"),
    ("value", "should ah sell"),
    ("value", "can ah sell"),
    ("value", "can ah buy"),
    ("value", "should get mail"),
    ("strategy", "rpg craft"),
    ("action", "rpg spell"),
    ("action", "rpg craft"),
    ("action", "rpg gossip talk"),
    ("action", "cast random spell"),
    ("action", "craft random item"),
    ("action", "gossip hello"),
    ("trigger", "rpg spell"),
    ("trigger", "rpg craft"),
    ("trigger", "rpg gossip talk"),
    ("value", "craft spells"),
    ("value", "can craft spell"),
    ("value", "should craft spell"),
    ("value", "has reagents for"),
    ("value", "train cost"),
    ("value", "trainable spells"),
]

# Rows the life strategies name but this round leaves inert: a missing trigger reads as null in RpgAction's search of
# the next rpg step, so the row is skipped, never mis-fired. `destroy all gray` has no creator in any build. The town
# role-play rows (`rpg spell`, `rpg craft`, `rpg gossip talk`) left this list with RPG_TOWN_KEYS.
UNREGISTERED = [
    ("strategy", "rpg guild"),
    ("trigger", "rpg heal"),
    ("trigger", "rpg repeat quest"),
    ("trigger", "rpg taxi"),
    ("trigger", "rpg discover"),
    ("trigger", "rpg home bind"),
    ("trigger", "rpg buy petition"),
    ("trigger", "rpg queue bg"),
    ("trigger", "rpg trade useful"),
    ("trigger", "rpg enchant"),
    ("trigger", "rpg duel"),
    ("action", "destroy all gray"),
    ("value", "vendor map"),
    ("value", "item vendor list"),
    ("value", "entry quest relation"),
    ("value", "quest guidp map"),
    ("value", "quest givers"),
    ("value", "trainable spell map"),
]

# The rpg files read these (PlayerbotAIConfig.cpp); the config ships them with the code's defaults.
CONFIG_KEYS = {
    "AiPlayerbot.RpgDelay": "10000",
    "AiPlayerbot.TurnInRpg": "0",
    "AiPlayerbot.RandombotsWalkingRPG": "0",
    "AiPlayerbot.JumpRandomChance": "0.20",
}


def read(relative):
    with open(os.path.join(ROOT, relative), encoding="utf-8") as f:
        return f.read()


class SliceMembership(unittest.TestCase):
    def test_the_eleven_sources_are_on_the_slice_list(self):
        paths = {line.strip() for line in read(LIST).splitlines() if line.strip() and not line.startswith("#")}
        for path in SOURCES:
            self.assertIn(path, paths)

    def test_the_roleplay_sources_are_on_the_slice_list(self):
        paths = {line.strip() for line in read(LIST).splitlines() if line.strip() and not line.startswith("#")}
        for path in ROLEPLAY_SOURCES:
            self.assertIn(path, paths)


class Generator(unittest.TestCase):
    def test_every_life_key_is_in_the_generator(self):
        for kind, key in KEYS:
            self.assertIn(key, gen.KEYS[kind], "%s '%s' is not in slice_gen_context.py" % (kind, key))

    def test_the_deliberately_inert_rows_stay_out(self):
        for kind, key in UNREGISTERED:
            self.assertNotIn(key, gen.KEYS[kind], "%s '%s' must not be registered" % (kind, key))
        self.assertNotIn("check mail", gen.KEYS["action"],
                         "check mail stays unregistered: mailbox collection runs via rpg get mail -> mail")

    def test_rpg_ah_vendor_arrival_is_wired(self):
        ah_action = read("ai/playerbot/strategy/actions/AhAction.cpp")
        self.assertIn('LowerCopy(query) == "vendor"', ah_action)
        self.assertIn("tbhost::ah_market::IsBuyCandidate", ah_action)
        self.assertIn("ItemUsage::ITEM_USAGE_EQUIP", ah_action)
        self.assertIn('event.getSource() == "rpg action"', ah_action)


class MailArrival(unittest.TestCase):
    """A free bot that travelled to a mailbox can take the mail (TBF #302).

    The rpg leg of the travel chooser builds every candidate as GuidPosition(guid, mapId, instanceId) and skips the ones
    that stay empty, so the constructor's live lookup is the seam between "the travel list walks the bot to the mailbox"
    and "rpg get mail fires". ForeverCore's game-object guid carries no spawn id, so the position has to come from the
    live map object; a guid that resolves nowhere silently removes the mailbox from every rpg target list - live: 24
    mail trips, no take, because the bot's pick stood next to the mailbox and still chose an NPC.
    """

    def test_a_game_object_position_comes_from_the_live_map_object(self):
        source = read("ai/playerbot/WorldPosition.cpp")
        start = source.index("void WorldPosition::set(const ObjectGuid& guid")
        case = source[start:source.index("case HighGuid::Creature:", start)]
        case = case[case.index("case HighGuid::GameObject:"):]
        self.assertIn("sMapMgr->FindMap(mapId, instanceId)", case)
        self.assertIn("map->GetGameObject(guid)", case)
        self.assertIn("set(go);", case)
        # The counter-keyed static-data route is what this core cannot answer; do not bring it back.
        self.assertNotIn("GetGameObjectData", case)

    def test_the_rpg_chooser_builds_candidates_through_that_constructor(self):
        chooser = read("ai/playerbot/strategy/actions/ChooseRpgTargetAction.cpp")
        self.assertIn("GuidPosition guidP(guid, bot->GetMapId(), bot->GetInstanceId());", chooser)
        # An empty candidate is dropped, so the constructor's live lookup is what keeps the mailbox in the list.
        self.assertIn('"not found on map/instance."', chooser)


# A key named inside a "group or"/"and" qualifier is invisible to slice_registry_check.py, which only parses macro
# arguments: an unregistered one reads the inert false at runtime and silently removes the whole row. The quest travel
# gates are the ones this bit: with `following party` missing, every quest destination - giver, taker and objective -
# answered inactive and no free bot walked to one.
GATE_SOURCE = "ai/playerbot/TravelMgr.cpp"


class QuestTravelGates(unittest.TestCase):
    def test_the_group_answer_and_every_verb_it_guards_are_registered(self):
        self.assertIn("following party", gen.KEYS["value"])
        gates = re.findall(r'"following party,([a-z ]+)::', read(GATE_SOURCE))
        self.assertGreaterEqual(len(gates), 4, "the quest travel gates no longer read 'following party' qualifiers")
        for name in gates:
            self.assertIn(name, gen.KEYS["value"], "value '%s' is gated in but not registered" % name)


class Registered(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.full = chk.full_registry()
        cls.registered = chk.slice_registry()

    def test_generated_context_registers_every_key_with_the_full_builds_creator(self):
        for kind, key in KEYS:
            self.assertIn(key, self.registered[kind], "%s '%s' is not in SliceAiObjectContext.cpp" % (kind, key))
            self.assertEqual(self.registered[kind][key]["expr"], self.full[kind][key]["expr"], key)

    def test_generated_context_is_up_to_date(self):
        proc = subprocess.run([sys.executable, os.path.join(HERE, "slice_gen_context.py"), "--check"],
                              capture_output=True, text=True, timeout=120)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)

    def test_registry_check_no_longer_lists_them(self):
        proc = subprocess.run([sys.executable, os.path.join(HERE, "slice_registry_check.py"), "--list"],
                              capture_output=True, text=True, timeout=300)
        self.assertEqual(proc.returncode, 0, proc.stdout[-2000:] + proc.stderr)
        self.assertIn("(a) slice keys that are not in the full build, or map elsewhere: 0", proc.stdout)

        # The listing is grouped by kind, so a key that exists as one kind (an action and a trigger may share a name)
        # only counts as missing in the kind the test asks about.
        sections = {"strategies": "strategy", "actions": "action", "triggers": "trigger", "values": "value"}
        missing = {}
        current = None
        for line in proc.stdout.splitlines():
            header = re.match(r"^  (strategies|actions|triggers|values):", line)
            if header:
                current = sections[header.group(1)]
                missing[current] = []
                continue
            if current and line.startswith("    "):
                missing[current].append(line)

        for kind, key in KEYS:
            self.assertFalse(any(re.match(r"^    %s  " % re.escape(key), line) for line in missing.get(kind, [])),
                             "%s '%s' is still on the missing list" % (kind, key))


class FreeKit(unittest.TestCase):
    def test_the_pure_kit_stays_the_same(self):
        self.assertIn('"grind", "group", "guild", "travel", "explore", "food"', read(KIT))
        self.assertIn('"grind", "group", "guild", "travel", "explore", "food"', read(KIT_TEST))
        kit = re.search(r"FreeWorldKit\(\)\s*\{\s*static char const\* const kit\[\] = \{([^}]*)\}", read(KIT))
        self.assertIsNotNone(kit)
        self.assertNotIn('"rpg"', kit.group(1))

    def test_the_factory_adds_rpg_to_a_free_bot_under_autodoquests(self):
        factory = read(FACTORY)
        # Scope to the function: an earlier helper in the same file also tests IsFreeBot(player) first.
        start = factory.index("void AiFactory::AddDefaultNonCombatStrategies(")
        free = re.search(r"IsFreeBot\(player\)[\s\S]*?return;\s*\}", factory[start:])
        self.assertIsNotNone(free, "the free-kit branch is gone")
        self.assertRegex(free.group(0),
                         r'if \(sPlayerbotAIConfig\.autoDoQuests\)\s*\{\s*'
                         r'nonCombatEngine->addStrategy\("rpg"\);\s*'
                         r'nonCombatEngine->addStrategy\("rpg craft"\);')

    def test_the_kit_comment_names_the_factory_add(self):
        self.assertIn("AiPlayerbot.AutoDoQuests", read(KIT))


class Config(unittest.TestCase):
    def test_the_rpg_config_keys_ship_with_the_code_defaults(self):
        conf = read(CONF)
        for key, value in CONFIG_KEYS.items():
            self.assertRegex(conf, r"(?m)^%s = %s$" % (re.escape(key), re.escape(value)))

    def test_the_generated_config_is_current(self):
        proc = subprocess.run([sys.executable, os.path.join(HERE, "gen_aiplayerbot_conf.py"), "--check"],
                              capture_output=True, text=True, timeout=300)
        self.assertEqual(proc.returncode, 0, proc.stdout + proc.stderr)


class TrainerValues(unittest.TestCase):
    # The reserve ("free money for::spells") and the sell gate read these two; without them both answered 0, so every
    # later buy saw the whole purse and `should sell` never flipped on a bot short of its next rank.
    def test_the_two_answers_read_the_host_catalog(self):
        value = read("forever/src/slice/SliceTrainerValues.cpp")
        self.assertIn("tbhost::travel::TrainableSpellRows(bot, TrainerTypeOf(getQualifier()))", value)
        self.assertIn("tbhost::travel::TrainableSpellCost(bot, TrainerTypeOf(getQualifier()))", value)

        header = read("forever/src/host/TbHostTravelPurposes.h")
        self.assertIn("std::vector<TrainerSpell const*> TrainableSpellRows(Player const* bot, uint32_t type)", header)
        self.assertIn("uint32_t TrainableSpellCost(Player const* bot, uint32_t type)", header)
        host = read("forever/src/host/TbHostTravelPurposes.cpp")
        self.assertIn("TrainableSpellRows(Player const* bot, uint32_t type)", host)
        self.assertIn("ForEachLearnableClassSpell(bot,", host)
        self.assertIn("if (!RowDueIgnoringMoney(bot, row))", host)
        self.assertIn("cached.rows = CollectTrainableSpellRows(bot, type);", host)

    def test_the_consumers_read_both_keys(self):
        maintenance = read("ai/playerbot/strategy/values/MaintenanceValues.cpp")
        self.assertIn('AI_VALUE2(uint32, "train cost", (uint32)TRAINER_TYPE_CLASS)', maintenance)
        self.assertIn('AI_VALUE2(std::vector<TrainerSpell const*>, "trainable spells", TRAINER_TYPE_CLASS)', maintenance)
        budget = read("ai/playerbot/strategy/values/BudgetValues.cpp")
        self.assertIn('moneyWanted = AI_VALUE2(uint32, "train cost", TRAINER_TYPE_CLASS);', budget)
        self.assertIn('moneyWanted = AI_VALUE2(uint32, "train cost", TRAINER_TYPE_TRADESKILLS);', budget)
        self.assertIn('moneyWanted = AI_VALUE2(uint32, "train cost", TRAINER_TYPE_MOUNTS);', budget)

    def test_the_shared_trainer_helpers_are_not_stubbed(self):
        stubs = read(STUBS)
        for line in ("uint32 TrainerSpellPrice(", "bool TrainerTrainsForFree(", "uint32 TrainerSpendableMoney("):
            self.assertIn(line, stubs)
        self.assertNotIn("TrainerValues.cpp (its spell map scans the 1.12 trainer templates) is not in the slice", stubs)


class StandIns(unittest.TestCase):
    def test_the_146_trainer_stand_ins_are_gone(self):
        stubs = read(STUBS)
        self.assertNotIn("RpgTrainTrigger::IsTrainerOf", stubs)
        self.assertNotIn("RpgTrainTrigger::TeachesAffordableSpell", stubs)

    def test_the_unported_services_answer_nothing_exists(self):
        stubs = read(STUBS)
        for line in ("bool IsOrderFishing(PlayerbotAI*) { NoteMisc(); return false; }",
                     "bool BuyPetitionAction::canBuyPetition(Player*) { NoteMisc(); return false; }"):
            self.assertIn(line, stubs)


if __name__ == "__main__":
    unittest.main()
