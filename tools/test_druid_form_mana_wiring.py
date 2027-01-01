"""A cat or bear leaves its form for a heal only when the mana covers the heal and the way back.

Direct druid heals share CastHealingSpellAction. In cat or bear form the action must ask the
spell's mana cost plus the mana cost of the form spell to shift back (cat, dire bear or bear
form), never a fixed number. A healer-role druid is untouched, and below the critical health
line with no other living healer of the group able to heal, the heal still goes out.

Run: python3 -m unittest tools/test_druid_form_mana_wiring.py
"""
import pathlib
import shutil
import subprocess
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
ACTIONS = ROOT / "ai/playerbot/strategy/actions"


def method_body(text, signature):
    """Brace-matched body of the method that starts at `signature`."""
    start = text.index(signature)
    open_brace = text.index("{", start)
    depth = 0
    for i in range(open_brace, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[start:i + 1]
    raise AssertionError("unbalanced braces in %s" % signature)


def heal_is_useful(text):
    return text[text.index("bool CastHealingSpellAction::isUseful()"):
                text.index("\n}", text.index("bool CastHealingSpellAction::isUseful()")) + 2]


FIXTURE = r'''
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using uint32 = unsigned;

enum ShapeshiftForm { FORM_NONE, FORM_CAT_FORM, FORM_BEAR_FORM, FORM_DIRE_BEAR_FORM };
enum Power { POWER_MANA };
constexpr int DIFFICULTY_NONE = 0;

struct Group;
struct Player;

struct Player
{
    ShapeshiftForm form = FORM_CAT_FORM;
    float healthPct = 100.0f;
    unsigned mana = 0;
    Group* group = nullptr;
    int map = 1;
    bool healer = false;
    bool alive = true;

    ShapeshiftForm GetShapeshiftForm() const { return form; }
    float GetHealthPct() const { return healthPct; }
    unsigned GetPower(Power) const { return mana; }
    Group* GetGroup() const { return group; }
    int GetMap() const { return map; }
    bool IsAlive() const { return alive; }
};

struct Group
{
    std::vector<Player*> members;
};

struct LiveGroupMembers
{
    std::vector<Player*> members;
    explicit LiveGroupMembers(Group* group)
    {
        if (group)
            members = group->members;
    }
    std::vector<Player*>::iterator begin() { return members.begin(); }
    std::vector<Player*>::iterator end() { return members.end(); }
};

struct PlayerbotAI
{
    Player* bot = nullptr;
    bool knowsDireBear = true;
    Player* GetBot() const { return bot; }
    bool HasSpell(char const* spell) const
    {
        return knowsDireBear && std::strcmp(spell, "dire bear form") == 0;
    }
    static bool IsHeal(Player* player) { return player && player->healer; }
};

struct SpellInfo
{
    uint32 id = 0;
    uint32 cost = 0;
};

struct SpellMgr
{
    SpellInfo heal{10, 100};
    SpellInfo cat{768, 40};
    SpellInfo dire{9634, 45};
    SpellInfo bear{5487, 35};

    SpellInfo const* GetSpellInfo(uint32 id, int) const
    {
        if (id == heal.id) return &heal;
        if (id == cat.id) return &cat;
        if (id == dire.id) return &dire;
        if (id == bear.id) return &bear;
        return nullptr;
    }
};

SpellMgr spellMgr;
SpellMgr* sSpellMgr = &spellMgr;

namespace TbSpellHelpers
{
inline uint32 PowerCost(SpellInfo const* info, Player const*) { return info ? info->cost : 0u; }
}

struct Config
{
    unsigned criticalHealth = 20;
} sPlayerbotAIConfig;

struct FakeValue
{
    uint32 value = 0;
    uint32 Get() const { return value; }
};

struct AiObjectContext
{
    uint32 catId = 768;
    uint32 direId = 9634;
    uint32 bearId = 5487;
    FakeValue value;

    FakeValue* GetValue(char const* name, char const* qualifier)
    {
        if (std::strcmp(name, "spell id") != 0)
            value.value = 0;
        else if (std::strcmp(qualifier, "cat form") == 0)
            value.value = catId;
        else if (std::strcmp(qualifier, "dire bear form") == 0)
            value.value = direId;
        else if (std::strcmp(qualifier, "bear form") == 0)
            value.value = bearId;
        else
            value.value = 0;
        return &value;
    }
};

#define AI_VALUE2(type, name, param) context->GetValue(name, param)->Get()

struct CastAuraSpellAction
{
    bool auraUseful = true;
    virtual ~CastAuraSpellAction() = default;
    virtual bool isUseful() { return auraUseful; }
};

struct CastHealingSpellAction : CastAuraSpellAction
{
    PlayerbotAI* ai = nullptr;
    Player* bot = nullptr;
    AiObjectContext* context = nullptr;
    uint32 spellId = 10;
    uint32 GetSpellID() const { return spellId; }
__BODY__
};

static int failures = 0;

static void expect(char const* name, bool got, bool want)
{
    if (got == want)
    {
        std::printf("PASS %s\n", name);
        return;
    }
    ++failures;
    std::printf("FAIL %s: got %s want %s\n", name,
        got ? "true" : "false", want ? "true" : "false");
}

int main()
{
    Player cat;
    PlayerbotAI ai;
    ai.bot = &cat;
    AiObjectContext context;
    CastHealingSpellAction heal;
    heal.ai = &ai;
    heal.bot = &cat;
    heal.context = &context;

    cat.form = FORM_NONE;
    heal.auraUseful = false;
    expect("base aura refusal wins in caster form", heal.isUseful(), false);
    heal.auraUseful = true;
    expect("caster form casts on zero mana", heal.isUseful(), true);

    cat.form = FORM_CAT_FORM;
    expect("cat form with no mana stays in form", heal.isUseful(), false);
    cat.mana = 100 + 40 - 1;
    expect("cat form one mana short stays in form", heal.isUseful(), false);
    cat.mana = 100 + 40;
    expect("cat form with heal and cat form cost casts", heal.isUseful(), true);

    cat.mana = 0;
    cat.healthPct = 19.0f;
    expect("critical cat with nobody else to heal casts on zero mana", heal.isUseful(), true);
    cat.healthPct = 20.0f;
    expect("cat at exactly the critical line still stays in form", heal.isUseful(), false);

    Player healer;
    healer.healer = true;
    Group group;
    group.members.push_back(&cat);
    group.members.push_back(&healer);
    cat.group = &group;
    cat.healthPct = 19.0f;
    expect("critical cat with another healer stays in form", heal.isUseful(), false);
    healer.alive = false;
    expect("dead other healer cannot heal the critical cat", heal.isUseful(), true);
    healer.alive = true;
    healer.map = 2;
    expect("other-map healer cannot heal the critical cat", heal.isUseful(), true);
    healer.map = 1;
    cat.healthPct = 50.0f;
    cat.mana = 140;
    expect("another healer does not change the mana rule", heal.isUseful(), true);

    cat.group = nullptr;
    cat.healthPct = 50.0f;
    healer.healer = true;
    cat.healer = true;
    cat.mana = 0;
    expect("healer-role druid is not touched", heal.isUseful(), true);
    cat.healer = false;

    cat.form = FORM_BEAR_FORM;
    ai.knowsDireBear = false;
    cat.mana = 100 + 35 - 1;
    expect("low bear one mana short of bear form stays in form", heal.isUseful(), false);
    cat.mana = 100 + 35;
    expect("low bear pays bear form spell cost, not dire bear", heal.isUseful(), true);

    ai.knowsDireBear = true;
    cat.form = FORM_DIRE_BEAR_FORM;
    cat.mana = 100 + 45 - 1;
    expect("dire bear one mana short of dire bear form stays in form", heal.isUseful(), false);
    cat.mana = 100 + 45;
    expect("dire bear pays dire bear form spell cost", heal.isUseful(), true);

    cat.form = FORM_CAT_FORM;
    heal.spellId = 20;
    sSpellMgr->heal.id = 20;
    sSpellMgr->heal.cost = 130;
    cat.mana = 130 + 40 - 1;
    expect("heal rank cost comes from the cast spell", heal.isUseful(), false);
    cat.mana = 130 + 40;
    expect("heal rank cost and form spell cost add up", heal.isUseful(), true);

    sSpellMgr->cat.cost = 55;
    cat.mana = 130 + 55 - 1;
    expect("form cost comes from the form spell", heal.isUseful(), false);
    cat.mana = 130 + 55;
    expect("form spell cost change moves the line", heal.isUseful(), true);

    return failures ? 1 : 0;
}
'''


class DruidFormManaWiringTest(unittest.TestCase):
    def test_heal_action_declares_the_gate(self):
        text = (ACTIONS / "GenericSpellActions.h").read_text(encoding="utf-8")
        start = text.index("class CastHealingSpellAction")
        body = text[start:text.index("\n    };", start)]
        self.assertIn("isUseful() override", body)

    def test_gate_reads_forms_spells_critical_health_and_other_healers(self):
        source = (ACTIONS / "GenericSpellActions.cpp").read_text(encoding="utf-8")
        body = heal_is_useful(source)
        for form in ("FORM_CAT_FORM", "FORM_BEAR_FORM", "FORM_DIRE_BEAR_FORM"):
            self.assertIn(form, body)
        self.assertIn("PlayerbotAI::IsHeal(bot)", body)
        self.assertIn("criticalHealth", body)
        self.assertIn("LiveGroupMembers", body)
        self.assertIn("IsHeal(member)", body)
        self.assertIn('"cat form"', body)
        self.assertIn('"dire bear form"', body)
        self.assertIn('"bear form"', body)
        self.assertIn("PowerCost", body)
        for fixed in ("768", "5487", "9634"):
            self.assertNotIn(fixed, body)

    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_heal_gate_behaviour(self):
        body = heal_is_useful((ACTIONS / "GenericSpellActions.cpp").read_text(encoding="utf-8"))
        body = body.replace("bool CastHealingSpellAction::isUseful()", "bool isUseful() override", 1)
        source = FIXTURE.replace("__BODY__", body)
        with tempfile.TemporaryDirectory(prefix="druid-form-mana-") as folder:
            work = pathlib.Path(folder)
            cpp = work / "test.cpp"
            exe = work / "test"
            cpp.write_text(source, encoding="utf-8")
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(cpp), "-o", str(exe)], cwd=work, check=True)
            subprocess.run([str(exe)], cwd=work, check=True)


if __name__ == "__main__":
    unittest.main()
