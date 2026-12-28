"""Execute the production hazard-chase branch against the core motion contract."""
import pathlib
import shutil
import subprocess
import tempfile
import unittest


class HazardChaseMotionTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_next_motion_update_after_hazard_spline(self):
        root = pathlib.Path(__file__).resolve().parents[1]
        source = (root / "ai/playerbot/strategy/actions/MovementActions.cpp").read_text()
        start = source.index("bool MovementAction::ChaseNearTarget(")
        start = source.index("bool const hazardPath = GeneratePathAvoidingHazards(path);", start)
        start = source.index("if (hazardPath)\n", start)
        start = source.index("{", start) + 1
        end = source.index("return true;", start) + len("return true;")
        branch = source[start:end]
        harness = r'''
#include <cassert>
#include <optional>
#include <string>
#include <vector>
using uint32 = unsigned;
namespace G3D { struct Vector3 {}; }
constexpr int MOVE_RUN = 0;
constexpr int MOTION_SLOT_DEFAULT = 0;
struct MotionMaster {
    // d94947b: full Clear removes idle too; MoveIdle restores it.
    // UpdateMotion checks !empty() before its deferred-cleanup fallback.
    // F core: the default generator (_defaultGenerator) and the active stack (_generators) are
    // separate slots: Clear() empties the active stack, Clear(MOTION_SLOT_DEFAULT) drops the
    // default generator, MoveIdle adds the idle one back (MotionMaster::DirectClear*).
    bool& moving;
    bool defaultGenerator = true;
    bool idlePending = false;
    std::vector<int> generators{1};  // the active stack: the chase generator
    void Clear() {
        generators.clear();
    }
    void Clear(int slot) {
        assert(slot == MOTION_SLOT_DEFAULT);
        defaultGenerator = false;
    }
    void MoveIdle() {
        defaultGenerator = true;
        idlePending = true;
    }
    void Update(unsigned) {
        assert(defaultGenerator || !generators.empty());
        if (idlePending) {
            idlePending = false;
            moving = false;
        }
    }
};
struct Unit {
    bool launchSucceeds = true, moving = false;
    MotionMaster motion{moving};
    std::string GetName() const { return "fixture"; }
    float GetSpeed(int) const { return 7; }
};
struct WorldPosition {
    float getX() const { return 0; }
    float getY() const { return 0; }
    float getZ() const { return 0; }
    float GetPathLength(const std::vector<WorldPosition>&) const { return 10; }
    std::vector<G3D::Vector3> toPointsArray(const std::vector<WorldPosition>& path) const {
        return std::vector<G3D::Vector3>(path.size());
    }
};
namespace Movement {
struct MoveSplineInit {
    Unit& unit;
    MoveSplineInit(Unit* unit) : unit(*unit) {}
    void MovebyPath(const std::vector<G3D::Vector3>&) {}
    int Launch() {
        // Core spline launch changes the spline, not the generator stack.
        unit.moving = unit.launchSucceeds;
        return unit.launchSucceeds ? 100 : 0;
    }
};
}
struct AoeHazardCircle {};
enum class CloudWalk { Allow, Refuse, FindMeleePoint };
enum class GroupLeader { None, Bot, Player };
struct PlayerbotAI { GroupLeader leader; };
namespace ai {
bool PlayerGroundRouteBlocked(PlayerbotAI*, Unit*, const std::vector<G3D::Vector3>&) { return false; }
bool RunWalkDoorVetoed(PlayerbotAI*, Unit*, const std::vector<G3D::Vector3>&, const char*) { return false; }
void RememberPlayerGroundWalk(PlayerbotAI*) {}
bool RestorePlayerGroundWalk(PlayerbotAI*) { return false; }
}
bool GroundReachOnFoot(PlayerbotAI* ai, Unit*) { return ai->leader == GroupLeader::Player; }
struct Log { template<class... T> void outDetail(const char*, T...) {} } sLog;
struct MovementAction {
    Unit* bot;
    PlayerbotAI* ai;
    bool waited = false;
    bool paced = false;
    bool PacesGroundReach() { return paced; }
    std::string getName() const { return "chase"; }
    CloudWalk CloudWalkVerdict(const std::vector<AoeHazardCircle>*, float, float, float, Unit*) {
        return CloudWalk::Allow;
    }
    void WaitForReach(float) { waited = true; }
    float MeshHoleSpellRange() const { return 0; }
    std::optional<bool> MeshHoleUnitWalk(Unit*, float, float) { return std::nullopt; }
    bool ExecuteHazardBranch(Unit* obj, float distance) {
        MotionMaster& mm = bot->motion;
        WorldPosition botPosition;
        std::vector<WorldPosition> path(3);
        const float distanceToTarget = 20;
        const std::vector<AoeHazardCircle>* clouds = nullptr;
        Unit* const chased = obj;
        {
'''
        harness += branch + r'''
        }
    }
};
void CheckHazardChase(bool succeeds, bool idleOnly, bool paced, GroupLeader leader) {
    Unit bot, target;
    bot.launchSucceeds = succeeds;
    if (idleOnly) bot.motion.generators.clear();
    PlayerbotAI ai{leader};
    MovementAction action{&bot, &ai};
    action.paced = paced;
    bool const expected = succeeds || !paced || leader != GroupLeader::Player;
    assert(action.ExecuteHazardBranch(&target, 3.0f) == expected);
    assert(action.waited == expected);
    assert(bot.moving == succeeds);
    assert(bot.motion.generators.empty());
    assert(bot.motion.defaultGenerator);
    bot.motion.Update(50);
    assert(bot.moving == succeeds);
    assert(bot.motion.generators.empty());
    assert(bot.motion.defaultGenerator);
}

int main() {
    for (bool succeeds : {true, false})
        for (bool idleOnly : {true, false})
            for (bool paced : {true, false})
                for (GroupLeader leader : {GroupLeader::None, GroupLeader::Bot, GroupLeader::Player})
                    CheckHazardChase(succeeds, idleOnly, paced, leader);
}
'''
        with tempfile.TemporaryDirectory(prefix="hazard-chase-") as folder:
            cpp = pathlib.Path(folder) / "test.cpp"
            exe = pathlib.Path(folder) / "test"
            cpp.write_text(harness)
            subprocess.run(["g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(cpp), "-o", str(exe)], check=True)
            subprocess.run([str(exe)], check=True)


if __name__ == "__main__":
    unittest.main()
