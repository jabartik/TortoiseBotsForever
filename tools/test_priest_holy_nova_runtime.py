"""Call the production Holy Nova action with controlled units, without a server."""

import os
import sys
import pathlib
import shutil
import subprocess
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_priest_combat_wiring import ACTION_HEADER, ACTIONS, TRIGGERS, ROOT


FAKES = r"""
#include "ai/playerbot/policy/class/PriestCombatPolicy.h"
#include "ai/playerbot/policy/combat/AreaSpellSafetyPolicy.h"

#include <cassert>
#include <list>
#include <string>

using uint32 = unsigned;
using ObjectGuid = unsigned;
struct Unit
{
    float distance = 0;
    float reach = 0;
    bool friendly = false;
    bool IsAlive() const { return true; }
    int FindMap() const { return 1; }
    float GetExactDist2d(Unit const*) const { return distance; }
    float GetPositionZ() const { return 0; }
    float GetCombatReach() const { return reach; }
};
using Player = Unit;
struct AiObjectContext
{
    std::list<ObjectGuid> attackers{1, 2, 3};
    unsigned spellId = 15237;
};
struct PlayerbotAI
{
    Player bot{0, 0, true};
    Unit currentTarget{12};
    Unit enemies[4]{{6}, {6}, {6}, {5}};
    AiObjectContext values;
    bool breakableCc = false;
    Player* GetBot() { return &bot; }
    AiObjectContext* GetAiObjectContext() { return &values; }
    Unit* GetUnit(ObjectGuid guid) { return &enemies[guid - 1]; }
};
#define AI_VALUE(type, name) (context->attackers)
#define AI_VALUE2(type, name, qualifier) (context->spellId)

struct SpellInfo {};
constexpr int DIFFICULTY_NONE = 0;
struct SpellMgr
{
    SpellInfo info;
    SpellInfo const* GetSpellInfo(uint32, int) const { return &info; }
} spellMgr;
auto* sSpellMgr = &spellMgr;

bool EnemyAreaOf(SpellInfo const*, bool& atTarget, float& radius)
{
    atTarget = false;
    radius = 8;
    return true;
}
struct CcGuard
{
    PlayerbotAI* ai;
    explicit CcGuard(PlayerbotAI* ai) : ai(ai) {}
    bool FightsGroup(Unit*) const { return true; }
    bool BreakableCcNear(Unit*, float) const { return ai->breakableCc; }
};
class CastSpellAction
{
public:
    CastSpellAction(PlayerbotAI* ai, char const*) : ai(ai) {}
    Unit* checkedTarget = nullptr;

    virtual bool isPossible()
    {
        Unit* target = checkedTarget = GetTarget();
        // Holy Nova is harmful, so even a friendly target in reach is refused.
        return target && !target->friendly &&
            (target == ai->GetBot() || target->distance <= range + target->reach + 0.5f);
    }

protected:
    PlayerbotAI* ai;
    float range = 0;
    virtual Unit* GetTarget() { return GetTargetName() == "self target" ? ai->GetBot() : &ai->currentTarget; }
    virtual std::string GetTargetName() { return "current target"; }
    virtual std::string GetReachActionName() { return "reach spell"; }
};
"""

CASES = r"""
int main()
{
    PlayerbotAI ai;
    ai::CastHolyNovaAction nova(&ai, true);
    assert(nova.isPossible()); // Current target at 12 yd, three engaged enemies at 6 yd.

    ai.values.attackers.push_back(4);
    assert(nova.isPossible());
    assert(nova.checkedTarget == &ai.enemies[3]);
    ai.values.attackers.pop_back();

    ai.enemies[2].distance = 9;
    assert(!nova.isPossible());
    ai.enemies[2].reach = 2;
    assert(nova.isPossible());
    ai.breakableCc = true;
    assert(!nova.isPossible());
    ai.breakableCc = false;

    ai::CastHolyNovaAction discipline(&ai);
    ai.values.attackers = {3};
    assert(!nova.isPossible());
    assert(discipline.isPossible()); // One engaged enemy whose reach overlaps the blast.
    ai.enemies[2].reach = 0;
    assert(!discipline.isPossible());
}
"""


class PriestHolyNovaRuntimeTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_cast_possibility_uses_the_priests_blast(self):
        nova = ACTION_HEADER.split("class CastHolyNovaAction", 1)[1].split("};", 1)[0]
        pack = TRIGGERS.split("using namespace ai;", 1)[1].split("bool PriestHolyNovaTrigger::IsActive()", 1)[0]
        cast = ACTIONS.split("using namespace ai;", 1)[1].split("bool PriestPartyBuffAction::isUseful()", 1)[0]
        declaration = pack.strip().splitlines()[0].replace("ai::", "") + ";"
        source = (
            FAKES
            + "\nnamespace ai { " + declaration + "\n"
            + "class CastHolyNovaAction" + nova + "};\n}\n"
            + pack + "\nusing namespace ai;\n" + cast + CASES
        )
        with tempfile.TemporaryDirectory(prefix="priest-holy-nova-") as directory:
            cpp = pathlib.Path(directory) / "test.cpp"
            executable = cpp.with_suffix("")
            cpp.write_text(source)
            subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], cwd=directory, check=True)


if __name__ == "__main__":
    unittest.main()
