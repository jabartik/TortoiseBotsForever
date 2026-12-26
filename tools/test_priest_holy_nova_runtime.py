"""Call the production Holy Nova action with controlled units, without a server."""

import pathlib
import shutil
import subprocess
import tempfile
import unittest

from test_priest_combat_wiring import ACTION_HEADER, ACTIONS, TRIGGERS, ROOT, body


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
    Player bot;
    Unit currentTarget{12};
    Unit enemies[3]{{6}, {6}, {6}};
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
    virtual bool isPossible()
    {
        // The base action accepts self without a reach check. Nova has zero targeted range.
        Unit* target = GetTargetName() == "self target" ? ai->GetBot() : &ai->currentTarget;
        return target == ai->GetBot() || target->distance <= 0.5f;
    }

protected:
    PlayerbotAI* ai;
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
    ai.enemies[2].distance = 9;
    assert(!nova.isPossible());
    ai.enemies[2].reach = 2;
    assert(nova.isPossible());
    ai.breakableCc = true;
    assert(!nova.isPossible());
}
"""


class PriestHolyNovaRuntimeTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_cast_possibility_uses_the_priests_blast(self):
        nova = ACTION_HEADER.split("class CastHolyNovaAction", 1)[1].split("};", 1)[0]
        pack = body(TRIGGERS, "bool ai::PriestHolyNovaInPlace(") + "\n}"
        cast = body(ACTIONS, "bool CastHolyNovaAction::isPossible()") + "\n}"
        source = (
            FAKES
            + "\nnamespace ai { bool PriestHolyNovaInPlace(PlayerbotAI*);\n"
            + "class CastHolyNovaAction" + nova + "};\n}\n"
            + pack + "\nusing namespace ai;\n" + cast + CASES
        )
        with tempfile.TemporaryDirectory(prefix="priest-holy-nova-") as directory:
            cpp = pathlib.Path(directory) / "test.cpp"
            executable = cpp.with_suffix("")
            cpp.write_text(source)
            subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(executable)], check=True)
            subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    unittest.main()
