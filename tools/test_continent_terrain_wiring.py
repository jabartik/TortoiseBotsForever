"""Both continents' terrain is held for the server's life.

The core keeps only a weak reference to a map's terrain. On a continent nobody has been on, every area read (a route
check, a farm route probe) built it from disk again and dropped it, on the calling thread. This test pins the hold.

Run:
  python3 tools/test_continent_terrain_wiring.py
"""
import pathlib
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
HOST = (ROOT / "forever/src/host/TbHostTravelPurposes.cpp").read_text()


def block(text, name):
    """The body of the first definition of `name`, matched by braces."""
    start = text.index(name)
    open_at = text.index("{", start)
    depth = 0
    for i in range(open_at, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if depth == 0:
                return text[open_at:i + 1]
    raise AssertionError("unbalanced body of " + name)


class ContinentTerrainWiringTest(unittest.TestCase):
    def test_both_continents_are_held(self):
        hold = block(HOST, "void HoldContinentTerrain()")
        self.assertIn("{ 0u, 1u }", hold)
        self.assertIn("LoadTerrain(mapId)", hold)
        self.assertIn("HeldContinents().push_back(", hold)

    def test_the_holder_is_never_destroyed(self):
        # A start that fails after OnWorldInitialized calls no OnShutdown: no static destructor may free terrain.
        self.assertIn("* const held = new ", block(HOST, "HeldContinents()\n{"))

    def test_the_server_holds_at_start(self):
        self.assertIn("tbhost::travel::HoldContinentTerrain();", block(SCRIPTS, "void OnWorldInitialized() override"))

    def test_the_server_releases_after_the_last_bot(self):
        shutdown = SCRIPTS[SCRIPTS.index('LogoutAll("server shutdown")'):]
        self.assertIn("tbhost::travel::ReleaseContinentTerrain();", shutdown)


if __name__ == "__main__":
    unittest.main()
