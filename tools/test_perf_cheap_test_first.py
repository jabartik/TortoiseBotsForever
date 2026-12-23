#!/usr/bin/env python3
"""The cheap test comes before the expensive one, with the same answers.

NearestUnitsValue::Calculate is compiled as it stands in the source against small stand-ins: no sight ray is cast for
a unit the list drops by type, and the list equals "seen and accepted" in the scan's order. The other places are
pinned in the source. Compiles with g++ (run it where C++ is built).
"""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
STRATEGY = ROOT / "ai" / "playerbot" / "strategy"


def text(rel):
    return (STRATEGY / rel).read_text()


HARNESS = r'''
#include <cassert>
#include <cstdio>
#include <list>
using ObjectGuid = int;
struct Unit { int id; bool safe, seen, wanted; int GetGUID() const { return id; } };
static int rays = 0;
struct Facade { bool IsWithinLOSInMap(void*, Unit* u) { ++rays; return u->seen; } } sServerFacade;
struct Ai { bool IsSafe(Unit* u) { return u->safe; } };
struct Value
{
    Ai aiStub; Ai* ai = &aiStub; void* bot = nullptr; bool ignoreLos = false;
    std::list<Unit*> scene;
    void FindUnits(std::list<Unit*>& t) { t = scene; }
    bool AcceptUnit(Unit* u) { return u->wanted; }
    CALCULATE
};

int main()
{
    Unit units[64];
    Value v;
    std::list<ObjectGuid> expected;
    int safeCount = 0, wantedCount = 0;
    for (int i = 0; i < 64; ++i)
    {
        units[i] = Unit{ i, i % 9 != 0, i % 3 != 0, i % 4 == 1 };
        v.scene.push_back(&units[i]);
        safeCount += units[i].safe;
        wantedCount += units[i].safe && units[i].wanted;
        if (units[i].safe && units[i].seen && units[i].wanted)
            expected.push_back(i);
    }
    assert(!expected.empty() && v.Calculate() == expected);
    assert(rays == wantedCount);
    std::printf("sight rays %d -> %d\n", safeCount, rays);
    rays = 0;
    v.ignoreLos = true;
    assert((int)v.Calculate().size() == wantedCount && rays == 0);
    return 0;
}
'''


class CheapTestFirst(unittest.TestCase):
    def test_no_ray_for_a_rejected_unit_and_the_same_list(self):
        header = text("values/NearestUnitsValue.h")
        start = header.index("virtual std::list<ObjectGuid> Calculate() override")
        body = header[start:header.index("protected:", start)].replace(" override", "")
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(HARNESS.replace("CALCULATE", body))
            build = subprocess.run(["g++", "-std=c++17", str(src), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            print(run.stdout.strip())

    def test_loot_out_of_range_is_refused_before_the_loot_object_is_built(self):
        source = text("actions/AddLootAction.cpp")
        body = source[source.index("bool AddAllLootAction::AddLoot("):]
        early = body.index("IsDistanceGreaterThan(sServerFacade.GetDistance2d(requester, target), lootDistanceToUse)")
        self.assertLess(early, body.index("LootObject loot(bot, guid, playerOrder);"))
        self.assertIn('!ai->HasStrategy("debug loot"', body[:early])

    def test_dangerous_elite_is_read_once_per_scan(self):
        source = text("values/GrindTargetValue.cpp")
        self.assertEqual(source.count('dangerousElite = AI_VALUE(Unit*, "dangerous elite");'), 2)
        self.assertEqual(source.count('if (!dangerousElite)\n'), 2)
        self.assertNotIn('if (Unit* elite = AI_VALUE(', source)

    def test_travel_target_is_looked_up_once_per_scan(self):
        source = text("values/PossibleRpgTargetsValue.cpp")
        self.assertEqual(source.count('GetValue<TravelTarget*>("travel target")'), 1)
        find = source.index("void PossibleRpgTargetsValue::FindUnits(")
        accept = source.index("bool PossibleRpgTargetsValue::AcceptUnit(")
        self.assertTrue(find < source.index('GetValue<TravelTarget*>("travel target")') < accept)


if __name__ == "__main__":
    unittest.main()
