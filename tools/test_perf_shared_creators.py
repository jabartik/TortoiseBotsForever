#!/usr/bin/env python3
"""The name -> creator maps of NamedObjectContext.h are shared by all objects of one type; created objects are not.

Compiles the real header with g++ (run it where C++ is built). `BYTES per bot` compares heap use with and without
sharing for a context of 1,400 names (glibc; the server's allocator may differ).
"""
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

HARNESS = r'''
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <malloc.h>
#include <memory>
#include <sstream>
using int32 = std::int32_t;
using uint32 = std::uint32_t;
class PlayerbotAI {};
#include "playerbot/strategy/NamedObjectContext.h"

struct Thing { int n = 0; Thing() = default; explicit Thing(int v) : n(v) {} virtual ~Thing() = default; };
static Thing* MakeOne(PlayerbotAI*) { return new Thing(1); }
static Thing* MakeTwo(PlayerbotAI*) { return new Thing(2); }

struct Big : ai::NamedObjectContext<Thing>
{
    Big()
    {
        for (int i = 0; i < 1400; ++i)
            creators["a creator name " + std::to_string(i)] = [](PlayerbotAI*) { return new Thing(); };
    }
};
// One type, but the constructor decides what a name makes: the maps must not be mixed up.
struct Choice : ai::NamedObjectContext<Thing>
{
    explicit Choice(bool two) { creators["x"] = two ? &MakeTwo : &MakeOne; }
};

static std::size_t Heap() { return mallinfo2().uordblks; }

int main()
{
    PlayerbotAI ai;
    ai::NamedObjectContextList<Thing> one, two;
    Big* a = new Big();
    Big* b = new Big();
    one.Add(a);
    two.Add(b);
    assert(&a->CreatorTable() == &b->CreatorTable());
    assert(a->CreatorTable().size() == 1400);
    Thing* first = one.GetObject("a creator name 7", &ai);
    Thing* second = two.GetObject("a creator name 7", &ai);
    assert(first && second && first != second);
    std::set<std::string> keys;
    b->GetSupportedKeys(keys);
    assert(keys.size() == 1400);
    one.Erase("a creator name 7");
    assert(two.GetObject("a creator name 7", &ai) == second);

    ai::NamedObjectContextList<Thing> c, d;
    c.Add(new Choice(false));
    d.Add(new Choice(true));
    assert(c.GetObject("x", &ai)->n == 1);
    assert(d.GetObject("x", &ai)->n == 2);

    ai::NamedObjectFactoryList<Thing> factories;
    factories.Add(new Big());
    Thing* made = factories.GetObject("a creator name 3", &ai);
    assert(made);
    delete made;

    std::size_t before = Heap();
    std::vector<std::unique_ptr<Big>> own;
    for (int i = 0; i < 100; ++i)
        own.push_back(std::make_unique<Big>());
    std::size_t const unshared = (Heap() - before) / 100;
    before = Heap();
    std::vector<std::unique_ptr<Big>> shared;
    for (int i = 0; i < 100; ++i)
    {
        shared.push_back(std::make_unique<Big>());
        shared.back()->ShareCreators();
    }
    std::size_t const after = (Heap() - before) / 100;
    std::printf("BYTES per bot: unshared %zu, shared %zu\n", unshared, after);
    assert(after * 20 < unshared);
    return 0;
}
'''


class SharedCreators(unittest.TestCase):
    def test_one_table_per_type_and_objects_per_bot(self):
        with tempfile.TemporaryDirectory() as tmp:
            src, exe = Path(tmp) / "h.cpp", Path(tmp) / "h"
            src.write_text(HARNESS)
            build = subprocess.run(
                ["g++", "-std=c++17", "-O1", "-I", str(ROOT / "ai"), "-I", str(ROOT / "forever/src"),
                 str(src), "-o", str(exe), "-pthread"], capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
            print(run.stdout.strip())


if __name__ == "__main__":
    unittest.main()
