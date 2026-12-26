#!/usr/bin/env python3
"""The four hazard scans ask the core for their one object type only, and find what they found before.

The four check classes are compiled as they stand in the source against small stand-ins and run over a mixed list of
objects, once offered everything and once offered only the masked type: the results must be equal. Counted: the number
of objects each check is asked about. Compiles with g++ (run it where C++ is built).
"""
import re
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VALUES = "ai/playerbot/strategy/values/NearestGameObjects.cpp"
RINGS = "forever/src/host/TbAreaTriggers.cpp"


def text(rel):
    return (ROOT / rel).read_text()


def class_of(source, name):
    start = source.index("class %s\n" % name)
    return source[start:source.index("\n};", start) + 3]


STUBS = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>
using uint32 = std::uint32_t;
enum TypeID { TYPEID_UNIT, TYPEID_PLAYER, TYPEID_GAMEOBJECT, TYPEID_DYNAMICOBJECT, TYPEID_CORPSE, TYPEID_AREATRIGGER };
struct WorldObject
{
    TypeID type; float x; uint32 map; bool in;
    TypeID GetTypeId() const { return type; }
    bool IsInWorld() const { return in; }
    uint32 GetMapId() const { return map; }
    float GetPositionX() const { return x; }
    float GetPositionY() const { return 0; }
    float GetPositionZ() const { return 0; }
    bool IsWithinDistInMap(WorldObject const* o, float r) const { return o->map == map && (o->x - x) * (o->x - x) <= r * r; }
};
'''

MAIN = r'''
template <class Check>
static void Same(Check check, TypeID type, char const* name)
{
    std::vector<WorldObject> all;
    for (int i = 0; i < 240; ++i)
        all.push_back(WorldObject{ TypeID(i % 6), float(i % 50), uint32(i % 11 == 0), i % 7 != 0 });
    std::vector<WorldObject*> before, after;
    int askedBefore = 0, askedAfter = 0;
    for (WorldObject& o : all)
    {
        ++askedBefore;
        if (check(&o))
            before.push_back(&o);
        if (o.type != type)   // what the core's type mask does
            continue;
        ++askedAfter;
        if (check(&o))
            after.push_back(&o);
    }
    assert(!before.empty() && before == after);
    std::printf("%s asked %d -> %d\n", name, askedBefore, askedAfter);
}

int main()
{
    WorldObject bot{ TYPEID_PLAYER, 0, 0, true };
    Same(DynamicObjectsInRangeCheck(&bot, 30), TYPEID_DYNAMICOBJECT, "cloud");
    Same(DynObjsNearPointCheck(0, 0, 0, 0, 30), TYPEID_DYNAMICOBJECT, "cloud-at-point");
    Same(AreaTriggersInRangeCheck(&bot, 30), TYPEID_AREATRIGGER, "ring");
    Same(AreaTriggersNearPointCheck(0, 0, 0, 0, 30), TYPEID_AREATRIGGER, "ring-at-point");
    return 0;
}
'''


class ScanMasks(unittest.TestCase):
    def test_each_scan_passes_its_type_mask(self):
        values = text(VALUES)
        self.assertIn("VisitGridObjects(bot, targets, u_check, scanRange, GRID_MAP_TYPE_MASK_DYNAMICOBJECT);", values)
        self.assertRegex(values, r"VisitGridObjectsAt\(x, y, map, targets, u_check, kTrapScanRangeYd,\s*GRID_MAP_TYPE_MASK_DYNAMICOBJECT\);")
        rings = text(RINGS)
        self.assertEqual(len(re.findall(r"searcher\([^;]*check,\s*GRID_MAP_TYPE_MASK_AREATRIGGER\);", rings)), 2)
        self.assertEqual(len(re.findall(r"check, mask\);", text("forever/src/host/TbGridHelpers.h"))), 2)

    def test_same_results_from_a_mixed_list(self):
        source = STUBS + "\n".join([class_of(text(VALUES), "DynamicObjectsInRangeCheck"),
                                    class_of(text(VALUES), "DynObjsNearPointCheck"),
                                    class_of(text(RINGS), "AreaTriggersInRangeCheck"),
                                    class_of(text(RINGS), "AreaTriggersNearPointCheck")]) + MAIN
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(source)
            build = subprocess.run(["g++", "-std=c++17", str(src), "-o", str(exe)], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            print(run.stdout.strip())


if __name__ == "__main__":
    unittest.main()
