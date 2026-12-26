"""Replay three Razorfen Downs openings against the tank's arrival and action checks."""
import pathlib
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()


def function(source, signature, indent=""):
    start = source.index(signature)
    end = source.index(f"\n{indent}}}", start) + len(indent) + 2
    return source[start:end]


STUBS = r"""
#include <cassert>
#include <string_view>
#include "ai/playerbot/policy/combat/TankPlayerPullPolicy.h"

enum { LINEOFSIGHT_ALL_CHECKS, UNIT_STATE_MELEE_ATTACKING, CAST_ANGLE_IN_FRONT, DIFFICULTY_NONE,
    SPELL_AURA_MOD_TAUNT, SPELL_EFFECT_ATTACK_ME };

struct Guid
{
    int value;
    bool operator==(Guid other) const { return value == other.value; }
    void Clear() { value = 0; }
};

struct Unit
{
    int id = 0;
    Unit* victim = nullptr;
    Guid GetGUID() const { return {id}; }
    Unit* GetVictim() const { return victim; }
};

struct Player : Unit
{
    bool inReach = false, armed = false, facing = false;
    bool IsWithinMeleeRange(Unit*) const { return inReach; }
    bool IsWithinLOSInMap(Unit*, int) const { return true; }
    bool HasUnitState(int) const { return armed; }
};

struct SpellInfo
{
    bool taunt = false;
    bool HasAura(int) const { return taunt; }
    bool HasEffect(int) const { return false; }
};

struct SpellMgr
{
    SpellInfo const* GetSpellInfo(int spell, int) const
    {
        static SpellInfo const taunt{true}, other;
        return spell == 1 ? &taunt : &other;
    }
} spells;
auto* const sSpellMgr = &spells;

namespace ai
{
    struct Event
    {
        explicit Event(char const*) {}
        bool ordered = false;
        bool IsPlayerOrder() const { return ordered; }
    };

    struct Action
    {
        explicit Action(Unit* unit) : target(unit) {}
        virtual ~Action() = default;
        Unit* target;
        Unit* GetTarget() const { return target; }
    };

    struct CastSpellAction : Action
    {
        CastSpellAction(Unit* target, int spell) : Action(target), spell(spell) {}
        int spell;
        int GetSpellID() const { return spell; }
    };
}
using ai::Event;

struct Facade
{
    bool isInFront(Player* bot, Unit*, float, int) const { return bot->facing; }
    void SetFacingTo(Player* bot, Unit*, bool) const { bot->facing = true; }
    bool IsFriendlyTo(Player*, Unit*) const { return false; }
} sServerFacade;
struct Config { float sightDistance = 60; } sPlayerbotAIConfig;

template <class T> struct Value
{
    T value{};
    T Get() const { return value; }
    void Reset() { value = {}; }
};
struct Context
{
    Value<Unit*> pick, current;
    Value<bool> invalid;
    template <class T> Value<T>* GetValue(char const*, char const* = "");
};
template <> Value<Unit*>* Context::GetValue<Unit*>(char const* name, char const*)
{
    return std::string_view(name) == "tank target" ? &pick : &current;
}
template <> Value<bool>* Context::GetValue<bool>(char const*, char const*) { return &invalid; }

struct PlayerbotAI
{
    Player tank;
    Player* bot = &tank;
    Context values;
    Context* aiObjectContext = &values;
    Unit opener{1}, add{2}, otherAdd{3}, player{4};
    Guid playerPullTarget_{1};
    bool playerPullChanged_ = false, waiting = false;
    unsigned now = 0;

    PlayerbotAI() { values.pick.value = &opener; }
    Unit* PlayerPullTarget()
    {
        return playerPullTarget_.value && ai::PlayerOpeningPriorityActive(0, now) ? &opener : nullptr;
    }
    bool CanMove(bool) const { return true; }
    void StartPlayerPullSwing();
    Unit* PlayerPullPriorityTarget();
    void NotePlayerPullHit(Unit* target);
};

struct WaitForAttackStrategy { static bool ShouldWait(PlayerbotAI const* ai) { return ai->waiting; } };
struct AttackAction
{
    explicit AttackAction(PlayerbotAI* owner) : ai(owner) {}
    PlayerbotAI* ai;
    bool isPossible() const { return true; }
    bool Execute(Event&)
    {
        ai->tank.victim = ai->values.pick.value;
        ai->values.current.value = ai->tank.victim;
        ai->tank.armed = true;
        return true;
    }
};
struct TankAssistAction : AttackAction { using AttackAction::AttackAction; };
"""


REPLAY = r"""
int main(int argc, char** argv)
{
    assert(argc == 2);
    auto const pull = std::string_view(argv[1]);
    PlayerbotAI ai;
    Event automatic("rotation");
    ai::CastSpellAction taunt(&ai.opener, 1), stun(&ai.opener, 2), strike(&ai.opener, 3), offTarget(&ai.add, 3);
    auto allows = [&](ai::Action& action) {
        return PlayerOpeningAllowsAction(ai.bot, ai.PlayerPullPriorityTarget(), &action, automatic);
    };
    auto arrive = [&](unsigned ms) {
        ai.now = ms - 1;
        ai.StartPlayerPullSwing();
        assert(!ai.tank.armed);
        ai.now = ms;
        ai.tank.inReach = true;
        ai.StartPlayerPullSwing();
        assert(ai.tank.armed && ai.tank.facing && ai.tank.victim == &ai.opener);
    };

    if (pull == "taunt") // At +2 s, Taunt at +3.1 s, first damage at +4.3 s.
    {
        arrive(2000);
        ai.now = 3100;
        assert(!allows(taunt));
        ai.opener.victim = &ai.player;
        assert(allows(taunt));
        ai.opener.victim = &ai.tank;
        assert(!allows(taunt));
        assert(allows(strike));
        ai.values.current.value = &ai.add;
        ai.StartPlayerPullSwing();
        assert(ai.values.current.value == &ai.opener);
    }
    else if (pull == "stun") // At +2.5 s, stun, turn to an add, first damage at +5.3 s.
    {
        arrive(2500);
        assert(allows(stun));
        assert(ai.tank.armed);
        assert(!allows(offTarget));
        assert(allows(strike));
        ai.NotePlayerPullHit(&ai.opener);
        assert(allows(offTarget));
    }
    else // At +1.4 s, changes at +3.4 s and +5.4 s, first damage at +14.8 s.
    {
        arrive(1400);
        ai.now = 3400;
        assert(!allows(offTarget));
        ai.now = 5400;
        offTarget.target = &ai.otherAdd;
        assert(!allows(offTarget));
        automatic.ordered = true;
        assert(allows(offTarget));
        automatic.ordered = false;
        ai.values.pick.value = &ai.otherAdd;
        assert(allows(offTarget)); // Healer protection or rescue won the tank pick.
        ai.values.pick.value = &ai.opener;
        ai.now = 8000;
        assert(allows(offTarget));
    }
}
"""


class TankFirstSwingReplay(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        scratch = tempfile.TemporaryDirectory()
        cls.addClassCleanup(scratch.cleanup)
        work = pathlib.Path(scratch.name)
        cpp = work / "replay.cpp"
        cls.replay = work / "replay"
        cpp.write_text("\n".join((
            STUBS,
            function(AI, "void PlayerbotAI::StartPlayerPullSwing()"),
            function(AI, "Unit* PlayerbotAI::PlayerPullPriorityTarget()"),
            function(AI, "void PlayerbotAI::NotePlayerPullHit("),
            function(ENGINE, "bool PlayerOpeningAllowsAction(", "    "),
            REPLAY,
        )))
        subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(cls.replay)], check=True)

    def test_taunt_pull(self):
        subprocess.run([self.replay, "taunt"], check=True)

    def test_stun_pull(self):
        subprocess.run([self.replay, "stun"], check=True)

    def test_switch_pull(self):
        subprocess.run([self.replay, "switch"], check=True)


if __name__ == "__main__":
    unittest.main()
