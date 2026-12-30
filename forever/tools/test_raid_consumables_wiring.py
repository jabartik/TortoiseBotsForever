#!/usr/bin/env python3
"""Wiring pins for #22 round 1: the raid-consumable table, the mode gate and the `.tb state` read-outs.

The Codex reviews of PR #291 found the holes this test keeps shut, and the pure rules are exercised by
forever/tools/test_raid_consumable_policy.cpp, which is built and run here (nothing else compiles it):
  * a config value outside 0, 1 and 2 is parsed by the policy and logged as an error: it stays off, so a typo never turns
    on the item-free casts (the old host formula mapped every value above 1 to free);
  * a free cast takes a category, not a generated row: the host asks the checked index for the row of the bot's own role
    and category, so a row the startup check dropped can never be cast or hand out the wrong buff;
  * a free cast refuses a category that is not due, and the out-of-combat gate is a pure policy function: a category the
    bot already holds is never applied again (a flask and the elixirs stack), and the combat guard cannot be dropped
    without a failure;
  * a slot a role has no item for is declared in the table and printed as `consnotcovered=`, so an incomplete role is never
    read as ready; the elixir slot is a flask row, or both elixir rows, or a declared leg (the generator's matrix test);
  * the weapon slot means the table's own temporary enchantment (a rogue poison or a shaman imbue does not count), and a
    stone or an oil only goes on the weapon family the table names;
  * a flask-group aura the table does not name (a Natural Flask) fills Forever's one-flask slot: the flask is not due and no
    flask is cast over it, while a stat-group aura carrying an effect outside the group (the Mongoose's critical strike) is
    never dropped on its covered stats alone.

Run: python3 -m unittest forever/tools/test_raid_consumables_wiring.py
     python3 forever/tools/test_raid_consumables_wiring.py --mutate   # must pass: every mutation is caught
"""
import pathlib
import shutil
import subprocess
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
POLICY = "ai/playerbot/policy/raid/RaidConsumablePolicy.h"
STACK_POLICY = "ai/playerbot/policy/raid/ConsumableStackPolicy.h"
POLICY_TEST = "forever/tools/test_raid_consumable_policy.cpp"
HOST = "forever/src/host/TbRaidConsumables.cpp"
STACK_HOST = "forever/src/host/TbConsumableStack.h"
STACK_ACTION = "ai/playerbot/strategy/actions/UseConsumableAction.cpp"
HOST_H = "forever/src/host/TbRaidConsumables.h"
STATE = "forever/src/host/TbPartyState.cpp"
COMPAT_F = "forever/src/host/TbRaidConsBridge.h"
CSV = "forever/data/raid/consumables.csv"
CONF = "forever/conf/tortoisebots.conf.dist"

SOURCES = (POLICY, STACK_POLICY, POLICY_TEST, HOST, STACK_HOST, HOST_H, STATE, COMPAT_F, CSV, CONF, STACK_ACTION)


def read(rel):
    return (ROOT / rel).read_text()


def sources():
    return {rel: read(rel) for rel in SOURCES}


def func(text, signature):
    """The text of the function whose definition line contains `signature` (up to its closing brace)."""
    i = text.index(signature)
    j = text.index("{", i)
    depth = 0
    for k in range(j, len(text)):
        if text[k] == "{":
            depth += 1
        elif text[k] == "}":
            depth -= 1
            if depth == 0:
                return text[i:k + 1]
    raise AssertionError("unbalanced braces after %r" % signature)


def pure_test_builds_and_passes(policy_text=None, policy_rel=POLICY):
    """Compile and run the pure policy test; with `policy_text`, build against that header (`policy_rel`) instead of the
    tree's."""
    gxx = shutil.which("g++")
    if not gxx:
        raise unittest.SkipTest("no g++")
    tmp = pathlib.Path(tempfile.mkdtemp())
    include = [str(ROOT)]
    if policy_text is not None:
        header = tmp / policy_rel
        header.parent.mkdir(parents=True)
        header.write_text(policy_text)
        include.insert(0, str(tmp))
    exe = tmp / "test_raid_consumable_policy"
    build = subprocess.run(
        [gxx, "-std=c++17", "-O1", "-Wall", "-Wextra"] +
        [arg for inc in include for arg in ("-I", inc)] +
        [str(ROOT / POLICY_TEST), "-o", str(exe)],
        capture_output=True, text=True, timeout=300)
    if build.returncode != 0:
        return "build failed:\n" + build.stdout + build.stderr
    run = subprocess.run([str(exe)], capture_output=True, text=True, timeout=120)
    if run.returncode != 0:
        return "case failed:\n" + run.stdout + run.stderr
    return ""


def check_pure_test(src):
    assert pure_test_builds_and_passes() == "", "the pure policy test does not pass"


def check_policy_owns_the_gates(src):
    text = src[POLICY]
    assert "inline bool ModeFromInt(std::int32_t value, Mode& mode)" in text
    assert "mode = Mode::Off;\n    return false;" in text
    assert "inline bool FreeCastStateOk(Mode mode, bool mapAllowed, bool alive, bool inCombat)" in text
    assert "return mode == Mode::Free && mapAllowed && alive && !inCombat;" in text
    assert "inline RowView const* DueFreeCastRow(Role role, Category category, std::uint32_t level," in text
    assert "if (!due)\n        return nullptr;" in text
    assert "inline bool WeaponFits(WeaponFamily family, std::uint32_t subClass)" in text
    assert "inline bool WeaponEnchantHeld(std::uint32_t mainHandEnchant" in text
    assert "inline std::vector<std::uint8_t> NotCoveredCategories(Role role, NotCovered const* declared" in text


def check_config_value_parsed_by_policy(src):
    body = func(src[HOST], "void LoadConfig()")
    assert "ai::raidcons::ModeFromInt(mode, config.mode)" in body
    assert "LOG_LEVEL_ERROR" in body
    assert "TortoiseBots.RaidConsumables = {} is not a mode" in body
    assert "? Mode::Free" not in body


def check_free_cast_takes_a_category_and_an_index_row(src):
    assert "bool ApplyFree(Player* bot, ai::raidcons::Category category);" in src[HOST_H]
    body = func(src[HOST], "bool ApplyFree(Player* bot, ai::raidcons::Category category)")
    assert "ai::raidcons::DueFreeCastRow(role, category, bot->GetLevel()" in body
    assert "indexViews.data()" in body
    # The generated table's cells never reach the casting boundary: a dropped row cannot be cast.
    assert "tbdata::raidcons::ConsumableRow" not in body
    assert "CategoryFromWord" not in body


def check_combat_guard_is_the_pure_gate(src):
    body = func(src[HOST], "bool ApplyFree(Player* bot, ai::raidcons::Category category)")
    assert "ai::raidcons::FreeCastStateOk(" in body
    assert "bot->IsAlive(), bot->IsInCombat()" in body
    # The category must be due before the row is chosen: a category the bot already holds is never applied again.
    assert "ai::raidcons::DueFreeCastRow(" in body


def check_index_views_are_built_with_the_index(src):
    body = func(src[HOST], "void BuildIndex()")
    assert "indexViews.clear();" in body
    assert "indexViews.push_back(view);" in body
    assert "view.weapon = row.weapon;" in body
    assert "indexViews.data()" in func(src[HOST], "std::vector<std::string> MissingCategories(Player* bot)")


def check_weapon_slot_is_the_tables_own_enchant(src):
    body = func(src[HOST], "bool Held(Player* bot, ai::raidcons::Category category, std::uint32_t& auraId)")
    assert "TableWeaponEnchant(bot) != 0" in body
    table = func(src[HOST], "std::uint32_t TableWeaponEnchant(Player* bot)")
    assert "TEMP_ENCHANTMENT_SLOT" in table
    assert "ai::raidcons::WeaponEnchantHeld(enchant, weaponEnchants.data(), weaponEnchants.size())" in table
    build = func(src[HOST], "void BuildIndex()")
    assert "TemporaryEnchantId(" in build
    assert "weaponEnchants.clear();" in build
    assert "weaponEnchants.push_back(enchant);" in build
    assert "MiscValue" in func(src[HOST], "std::uint32_t TemporaryEnchantId(SpellInfo const& spell)")


def check_weapon_family_gates_both_modes(src):
    bag = func(src[HOST], "ai::raidcons::BagUse BagUseFor(Player* bot, ai::raidcons::Category category)")
    assert "ai::raidcons::BagRow(role, category, bot->GetLevel()" in bag
    assert "MainHandFacts(equipped)" in bag
    apply = func(src[HOST], "bool ApplyFree(Player* bot, ai::raidcons::Category category)")
    assert "ai::raidcons::MainHand const mainHand = MainHandFacts(equipped);" in apply
    policy = src[POLICY]
    assert "return mainHand.weapon && WeaponFits(family, mainHand.subClass);" in policy
    row_rule = func(policy, "inline RowView const* BagRow(")
    assert "if (category == Category::Weapon && !WeaponRowFits(row.weapon, mainHand))" in row_rule


def check_state_read_out_names_the_uncovered_slots(src):
    state = src[STATE]
    assert '"consnotcovered"' in state
    assert "TortoiseBots::raidcons::NotCoveredCategories(bot)" in state
    assert "std::vector<std::string> NotCoveredCategories(Player* bot);" in src[HOST_H]


def check_compat_pair_takes_a_category(src):
    forever = src[COMPAT_F]
    assert "inline bool RaidConsApplyFreeCompat(Player* bot, int category)" in forever
    assert "RaidConsRowCompat" not in forever


def check_stacking_gates_raid_upkeep(src):
    # Both raid upkeep paths ask Forever's stacking before they spend a row, and the brain's own consumable picker asks the
    # same question: an elixir or scroll whose stat a stronger buff or elixir already covers is skipped for the next row or
    # category, while a weaker held rule-4 buff never blocks the upgrade.
    stack = src[STACK_POLICY]
    assert "inline bool AuraWasted(StackFacts const& facts)" in stack
    assert "inline bool ExclusiveHighestWasted(std::int32_t candidateAmount, std::size_t candidateEffects," in stack
    policy = src[POLICY]
    assert "template <class HoldsItem, class RowUsable = AnyRow>" in policy
    assert "if (!usable(row))" in func(policy, "inline RowView const* BagRow(")
    assert "if (!usable(row))" in func(policy, "inline RowView const* DueFreeCastRow(")
    host = src[HOST]
    assert "tbhost::constack::AuraAddsNothing(bot, row.aura, row.spell)" in func(
        host, "bool RowAddsNothing(Player* bot, ai::raidcons::RowView const& row)")
    bag = func(host, "ai::raidcons::BagUse BagUseFor(Player* bot, ai::raidcons::Category category)")
    assert "RowAddsNothing(bot, row)" in bag
    assert "held, usable);" in bag
    apply = func(host, "bool ApplyFree(Player* bot, ai::raidcons::Category category)")
    assert "RowAddsNothing(bot, row)" in apply
    assert "indexViews.size(), false, usable, flaskSlotHeld);" in apply
    brain = src[STACK_ACTION]
    assert "tbhost::constack::AuraAddsNothing(bot, auraSpell, candidate.spellId)" in func(
        brain, "bool UseConsumableAction::StackWasted(const ConsumableCandidate& candidate) const")


def check_flask_slot_and_other_effects(src):
    # Forever's one-flask group (1400922) holds the four vanilla flasks the table names and the Natural flasks it does not,
    # so any member fills the slot: the due list, the free cast and the bag path ask the core's group, and the read-out says
    # which flask fills it. A stat-group aura is dropped only when every effect it carries is covered: the group is pinned to
    # SPELL_AURA_MOD_STAT, so another effect (the Mongoose's critical strike) still applies.
    stack_host = src[STACK_HOST]
    facts = func(stack_host, "inline ai::constack::StackFacts StackFactsOf(")
    assert "facts.otherEffects = true" in facts
    assert "SPELL_AURA_MOD_STAT" in facts
    flask_group = func(stack_host, "inline std::uint32_t FlaskGroupAura(Player* bot)")
    assert "kForeverFlaskGroup" in flask_group
    assert "IsSpellMemberOfSpellGroup" in flask_group
    assert "if (facts.ruleOneGroup && facts.ruleOneGroupHeld)" in src[STACK_POLICY]
    policy = src[POLICY]
    assert "if (flaskSlotHeld)" in func(policy, "inline std::vector<std::uint8_t> DueCategories(")
    assert "count, flaskSlotHeld)" in func(policy, "inline RowView const* DueFreeCastRow(")
    host = src[HOST]
    assert "FlaskGroupAura(bot)" in func(host, "std::vector<std::string> MissingCategories(Player* bot)")
    apply = func(host, "bool ApplyFree(Player* bot, ai::raidcons::Category category)")
    assert "FlaskGroupAura(bot)" in apply
    assert "usable, flaskSlotHeld)" in apply
    bag = func(host, "ai::raidcons::BagUse BagUseFor(Player* bot, ai::raidcons::Category category)")
    assert "Category::Flask && tbhost::constack::FlaskGroupAura(bot) != 0" in bag
    assert "FlaskGroupAura(bot)" in func(
        host, "bool Held(Player* bot, ai::raidcons::Category category, std::uint32_t& auraId)")


def check_table_resolves_every_role_slot(src):
    text = src[CSV]
    rows = [line for line in text.splitlines()
            if line.strip() and not line.startswith("#") and line.startswith(tuple(
                "tank,melee,ranged,caster,healer".split(",")))]
    pairs = {tuple(line.split(",")[:2]) for line in rows if line.split(",")[1] != "reason"}
    declared = {tuple(line.split(",")[:2]) for line in rows if line.split(",")[1] == "reason" and len(line.split(",")) == 3}
    for role in ("tank", "melee", "ranged", "caster", "healer"):
        # The documented loadout: a flask, or a battle and a guardian elixir; a food buff; a weapon stone or oil. Each is a
        # row or a declared gap, and the elixir slot is a flask row or both elixir rows or the missing leg declared.
        assert (role, "flask") in pairs or ((role, "battle") in pairs and (role, "guardian") in pairs) or \
            any((role, leg) in declared for leg in ("battle", "guardian")), role
        for slot in ("food", "weapon"):
            assert (role, slot) in pairs or (role, slot) in declared, "%s/%s" % (role, slot)
    # The R1 fix: a melee or hunter bot holding only its battle elixir must see the guardian slot again.
    for role in ("melee", "ranged"):
        assert (role, "guardian") in pairs, "%s/guardian has no row" % role
        assert (role, "battle") in pairs, "%s/battle has no row" % role


def check_table_names_the_weapon_family(src):
    text = src[CSV]
    header = [line for line in text.splitlines() if line.startswith("role,category")]
    assert header and header[0] == "role,category,item_id,spell_id,aura_id,min_level,weapon,note"
    assert "melee,weapon,18262,22756,0,50,edged," in text
    assert "melee,weapon,12404,16138,0,35,edged," in text
    assert "caster,weapon,20749,25122,0,45,any," in text
    assert "healer,weapon,20748,25123,0,45,any," in text


def check_conf_documents_the_modes_and_the_read_out(src):
    conf = src[CONF]
    # The description is wrapped, so compare its words, not its lines.
    words = " ".join(conf.replace("#", " ").split())
    assert "TortoiseBots.RaidConsumables = 0" in conf
    assert "A value outside 0, 1 and 2 is a config error" in words
    assert "consnotcovered=" in conf


CHECKS = {
    "pure-test": check_pure_test,
    "policy-owns-the-gates": check_policy_owns_the_gates,
    "config-value": check_config_value_parsed_by_policy,
    "free-cast-index": check_free_cast_takes_a_category_and_an_index_row,
    "combat-guard": check_combat_guard_is_the_pure_gate,
    "index-views": check_index_views_are_built_with_the_index,
    "held-weapon-enchant": check_weapon_slot_is_the_tables_own_enchant,
    "weapon-family": check_weapon_family_gates_both_modes,
    "state-read-out": check_state_read_out_names_the_uncovered_slots,
    "compat-pair": check_compat_pair_takes_a_category,
    "stacking": check_stacking_gates_raid_upkeep,
    "flask-slot": check_flask_slot_and_other_effects,
    "table-slots": check_table_resolves_every_role_slot,
    "table-weapon-family": check_table_names_the_weapon_family,
    "conf": check_conf_documents_the_modes_and_the_read_out,
}


class RaidConsumablesWiring(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.src = sources()

    def test_pure_test_compiles_and_passes(self):
        check_pure_test(self.src)

    def test_the_policy_owns_the_gates(self):
        check_policy_owns_the_gates(self.src)

    def test_the_config_value_is_parsed_by_the_policy_and_logged(self):
        check_config_value_parsed_by_policy(self.src)

    def test_the_free_cast_takes_a_category_and_casts_an_index_row(self):
        check_free_cast_takes_a_category_and_an_index_row(self.src)

    def test_the_combat_guard_is_the_pure_gate(self):
        check_combat_guard_is_the_pure_gate(self.src)

    def test_the_index_views_are_built_with_the_index(self):
        check_index_views_are_built_with_the_index(self.src)

    def test_the_weapon_slot_is_the_tables_own_enchant(self):
        check_weapon_slot_is_the_tables_own_enchant(self.src)

    def test_the_weapon_family_gates_both_modes(self):
        check_weapon_family_gates_both_modes(self.src)

    def test_the_state_read_out_names_the_uncovered_slots(self):
        check_state_read_out_names_the_uncovered_slots(self.src)

    def test_the_compat_pair_takes_a_category(self):
        check_compat_pair_takes_a_category(self.src)

    def test_the_stacking_rules_gate_the_raid_upkeep(self):
        check_stacking_gates_raid_upkeep(self.src)

    def test_a_flask_group_aura_fills_the_flask_slot(self):
        check_flask_slot_and_other_effects(self.src)

    def test_the_table_resolves_every_role_slot(self):
        check_table_resolves_every_role_slot(self.src)

    def test_the_table_names_the_weapon_family(self):
        check_table_names_the_weapon_family(self.src)

    def test_the_conf_documents_the_modes_and_the_read_out(self):
        check_conf_documents_the_modes_and_the_read_out(self.src)


# (name, check, source) -> a mutation of one source that the check must reject. The combat guard is also removed from the
# pure policy function, and the pure test must then fail to build or fail a case.
MUTATIONS = (
    ("host-no-combat", "combat-guard", HOST,
     "ai::raidcons::FreeCastStateOk(ModeFor(bot), CategoryMapAllows(bot, category), bot->IsAlive(), bot->IsInCombat())",
     "ai::raidcons::FreeCastStateOk(ModeFor(bot), CategoryMapAllows(bot, category), true, false)"),
    ("host-held-any-enchant", "held-weapon-enchant", HOST,
     "return TableWeaponEnchant(bot) != 0;",
     "return MainHandItem(bot) && MainHandItem(bot)->GetEnchantmentId(TEMP_ENCHANTMENT_SLOT) != 0;"),
    ("host-bag-ignores-family", "weapon-family", HOST,
     "return ai::raidcons::BagRow(role, category, bot->GetLevel(), MainHandFacts(equipped),\n            indexViews.data(), indexViews.size(), held, usable);",
     "return static_cast<ai::raidcons::RowView const*>(nullptr);"),
    ("policy-no-family", "weapon-family", POLICY,
     "if (category == Category::Weapon && !WeaponRowFits(row.weapon, mainHand))",
     "if (category == Category::Weapon && !mainHand.weapon)"),
    ("host-bag-ignores-stacking", "stacking", HOST,
     "indexViews.data(), indexViews.size(), held, usable);",
     "indexViews.data(), indexViews.size(), held);"),
    ("policy-combat", "pure-test", POLICY,
     "return mode == Mode::Free && mapAllowed && alive && !inCombat;",
     "return mode == Mode::Free && mapAllowed && alive;"),
    ("policy-due", "pure-test", POLICY,
     "    if (!due)\n        return nullptr;\n",
     ""),
    # The two Codex round-2 findings: a rule-3 aura's other effects keep it useful, and a flask-group aura the table does not
    # name fills the flask slot.
    ("policy-other-effects", "pure-test", STACK_POLICY,
     "if (!facts.otherEffects && !facts.granted.empty()",
     "if (!facts.granted.empty()"),
    ("policy-flask-due", "pure-test", POLICY,
     "    if (flaskSlotHeld)\n        held[static_cast<std::size_t>(Category::Flask)] = true;\n",
     ""),
    ("host-no-other-effects", "flask-slot", STACK_HOST,
     "facts.otherEffects = true;",
     "facts.otherEffects = false;"),
    ("host-free-no-flask-slot", "flask-slot", HOST,
     "bool const flaskSlotHeld = tbhost::constack::FlaskGroupAura(bot) != 0;\n    bool const weaponHeld",
     "bool const flaskSlotHeld = false;\n    bool const weaponHeld"),
    ("host-due-no-flask-slot", "flask-slot", HOST,
     "bool const flaskSlotHeld = tbhost::constack::FlaskGroupAura(bot) != 0;\n    std::vector<std::uint8_t> const due",
     "bool const flaskSlotHeld = false;\n    std::vector<std::uint8_t> const due"),
    ("host-bag-no-flask-slot", "flask-slot", HOST,
     "if (category == Category::Flask && tbhost::constack::FlaskGroupAura(bot) != 0)",
     "if (false)"),
)


def run_mutations():
    base = sources()
    failed = []
    for name, check, rel, old, new in MUTATIONS:
        if old not in base[rel]:
            failed.append("%s: target text not found in %s" % (name, rel))
            continue
        mutated = dict(base)
        mutated[rel] = base[rel].replace(old, new, 1)
        try:
            if check == "pure-test":
                problem = pure_test_builds_and_passes(policy_text=mutated[rel], policy_rel=rel)
                if not problem:
                    failed.append("%s: mutation was NOT caught (the pure test still passes)" % name)
                continue
            CHECKS[check](mutated)
        except AssertionError:
            continue
        failed.append("%s: mutation was NOT caught" % name)
    if failed:
        print("MUTATE FAIL:\n  " + "\n  ".join(failed))
        return 1
    print("MUTATE OK: %d/%d mutations caught" % (len(MUTATIONS), len(MUTATIONS)))
    return 0


if __name__ == "__main__":
    if "--mutate" in sys.argv:
        sys.exit(run_mutations())
    unittest.main()
