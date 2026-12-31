"""Replay dungeon openings against the tank's arrival, targeting and combat checks."""
import pathlib
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()
COMBAT = (ROOT / "ai/playerbot/strategy/triggers/BotStateTriggers.cpp").read_text()


def function(source, signature, indent=""):
    start = source.index(signature)
    end = source.index(f"\n{indent}}}", start) + len(indent) + 2
    return source[start:end]


STUBS = r"""
#include <cassert>
#include <cmath>
#include <string_view>
#include <vector>
#include "ai/playerbot/policy/combat/AttackerOfNonTankPolicy.h"
#include "ai/playerbot/policy/combat/TankPlayerPullPolicy.h"

enum { LINEOFSIGHT_ALL_CHECKS, UNIT_STATE_MELEE_ATTACKING, CAST_ANGLE_IN_FRONT, DIFFICULTY_NONE,
    SPELL_AURA_MOD_TAUNT, SPELL_EFFECT_ATTACK_ME, SPELL_AURA_DAMAGE_SHIELD, SPELL_AURA_PROC_TRIGGER_DAMAGE,
    UNIT_STATE_CHASE_MOVE };

struct Guid
{
    int value;
    bool operator==(Guid other) const { return value == other.value; }
    bool operator!=(Guid other) const { return value != other.value; }
    bool IsEmpty() const { return value == 0; }
    void Clear() { value = 0; }
};

struct Player;
struct PlayerbotAI;
struct Unit
{
    int id = 0;
    Unit* victim = nullptr;
    bool isPlayer = false, friendly = false;
    bool casting = false;
    bool boss = false;
    bool moving = false;
    bool alive = true, evading = false, charmed = false;
    int instance = 1;
    float x = 0, y = 0, z = 0;
    Guid GetGUID() const { return {id}; }
    Unit* GetVictim() const { return victim; }
    Player* ToPlayer();
    Unit* ToCreature() { return isPlayer ? nullptr : this; }
    bool IsDungeonBoss() const { return boss; }
    bool IsAlive() const { return alive; }
    bool IsInEvadeMode() const { return evading; }
    bool IsCharmed() const { return charmed; }
    bool IsInCombat() const { return true; }
    bool IsPlayer() const { return isPlayer; }
    bool IsCreature() const { return !isPlayer; }
    bool IsInMap(Unit const* other) const { return instance == other->instance; }
    Unit const& GetThreatManager() const { return *this; }
    float GetThreat(Player const*) const { return 0.0f; }
    bool HasUnitState(int state) const { return state == UNIT_STATE_CHASE_MOVE && moving; }
    bool IsNonMeleeSpellCast(bool) const { return casting; }
    bool IsWithinDistInMap(Unit const* target, float range) const
    {
        return GetExactDist(target) <= range;
    }
    float GetExactDist(Unit const* target) const { return std::hypot(target->x - x, target->y - y, target->z - z); }
    bool IsWithinMeleeRange(Unit const* target) const { return IsWithinDistInMap(target, 5.0f); }
};
using Creature = Unit;

struct Group
{
    bool raid = false, botLed = false;
    Player* leader = nullptr;
    std::vector<Player*> members;
    bool isRaidGroup() const { return raid; }
    bool IsLeader(Guid guid) const;
};
Group party;

struct Player : Unit
{
    bool inReach = false, armed = false, facing = false;
    bool tank = false, healer = false, real = false;
    float health = 100.0f;
    Group* group = &party;
    Guid selection{};
    std::vector<Unit*> attackers;
    Player() { isPlayer = true; }
    Group* GetGroup() const { return group; }
    Guid GetTarget() const { return selection; }
    float GetHealthPct() const { return health; }
    bool IsWithinMeleeRange(Unit*) const { return inReach; }
    bool IsWithinLOSInMap(Unit*, int) const { return true; }
    bool HasUnitState(int) const { return armed; }
    auto const& getAttackers() const { return attackers; }
};
Player* Unit::ToPlayer() { return isPlayer ? static_cast<Player*>(this) : nullptr; }
bool Group::IsLeader(Guid guid) const { return leader && leader->GetGUID() == guid; }
auto const& LiveGroupMembers(Group* group) { return group->members; }

namespace TortoiseBots::aoe
{
    bool PlayerLedDungeon(Player* bot)
    {
        Group* group = bot->GetGroup();
        return group && !group->raid && !group->botLed && group->leader && group->leader->real;
    }
}

namespace TortoiseBots::BotCommands
{
    Guid BotLedRunLeadOfParty(Player* bot) { return {bot->GetGroup()->botLed ? 1 : 0}; }
}

enum class BotState { BOT_STATE_NON_COMBAT, BOT_STATE_COMBAT, BOT_STATE_REACTION };

struct SpellInfo
{
    bool taunt = false, shield = false, block = false;
    bool HasAura(int aura) const
    {
        return (aura == SPELL_AURA_MOD_TAUNT && taunt) || (aura == SPELL_AURA_DAMAGE_SHIELD && shield) ||
            (aura == SPELL_AURA_PROC_TRIGGER_DAMAGE && block);
    }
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
    bool IsBossUnit(Unit* unit) { return unit->boss; }
    Player* PlayerDungeonRealPlayer(PlayerbotAI*, Player* bot, bool) { return bot->GetGroup()->leader; }

    struct Event
    {
        explicit Event(char const*) {}
        bool ordered = false;
        bool IsPlayerOrder() const { return ordered; }
    };

    struct Action
    {
        explicit Action(Unit* unit, std::string_view name = {}) : target(unit), name(name) {}
        virtual ~Action() = default;
        Unit* target;
        std::string_view name;
        std::string_view getName() const { return name; }
        Unit* GetTarget() const { return target; }
    };

    struct CastSpellAction : Action
    {
        CastSpellAction(Unit* target, int spell) : Action(target), spell(spell) {}
        int spell;
        int GetSpellID() const { return spell; }
        virtual bool IsTaunt() const { return false; }
        virtual bool StopsCastOf(Unit*) const { return false; }
    };

    // As the interrupt rows and the paladin's taunt answer (test_tank_fast_wiring.py holds the real ones).
    struct CastInterruptAction : CastSpellAction
    {
        using CastSpellAction::CastSpellAction;
        bool StopsCastOf(Unit* unit) const override { return unit->casting; }
    };

    struct CastFuryTauntAction : CastSpellAction
    {
        using CastSpellAction::CastSpellAction;
        bool IsTaunt() const override { return true; }
    };
}
using ai::Event;

struct Facade
{
    bool isInFront(Player* bot, Unit*, float, int) const { return bot->facing; }
    void SetFacingTo(Player* bot, Unit*, bool) const { bot->facing = true; }
    bool IsFriendlyTo(Player*, Unit* unit) const { return unit->friendly; }
} sServerFacade;

struct PossibleTriggersValue { static bool IsHazardOnly(Unit const*) { return false; } };
bool CanEndCombat(Player* bot)
{
@NEARBY_ATTACK_CHECK@
    return true;
}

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
    Unit opener{1}, add{2}, otherAdd{3};
    Player player;
    Guid playerPullTarget_{1}, playerPullLeader_{4};
    bool playerPullEnded_ = false, playerPullBossFight_ = false, playerPullChanged_ = false;
    bool waiting = false, isWaiting = false;
    unsigned playerPullStartedMs_ = 0;
    inline static unsigned now = 0;

    PlayerbotAI()
    {
        values.pick.value = &opener;
        tank.tank = true;
        player.id = 4;
        player.real = true;
        party.leader = &player;
    }
    Player* GetBot() { return bot; }
    Context* GetAiObjectContext() { return aiObjectContext; }
    static bool IsTank(Player* member) { return member->tank; }
    bool HasStrategy(char const*, BotState) const { return false; }
    Unit* PlayerPullTarget();
    void EndPlayerPull();
    Unit* GetUnit(Guid guid)
    {
        for (Unit* unit : { &opener, &add, &otherAdd })
            if (unit->GetGUID() == guid)
                return unit;
        return nullptr;
    }
    bool CanMove(bool) const { return true; }
    void StartPlayerPullSwing();
    Unit* PlayerPullPriorityTarget(bool lockOnly = true);
    void NotePlayerPullHit(Unit* target, bool melee);
};

struct WorldTimer { static unsigned getMSTime() { return PlayerbotAI::now; } };
struct PullStrategy
{
    Unit* target = nullptr;
    bool commandActive = false, playerOrdered = false;
    static PullStrategy* Get(PlayerbotAI*) { static PullStrategy pull; return &pull; }
    bool IsCommandActive() const { return commandActive; }
    bool IsPullPlayerOrdered() const { return playerOrdered; }
    bool HasTarget() const { return target != nullptr; }
    Unit* GetTarget() const { return target; }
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
        ai->tank.selection = ai->tank.victim->GetGUID();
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
        return PlayerOpeningAllowsAction(&ai, ai.PlayerPullPriorityTarget(), &action, automatic);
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

    if (pull == "orange-side")
    {
        Player leader, healer, damage, secondDamage;
        leader.id = 10;
        leader.real = true;
        healer.healer = true;
        ai.tank.tank = true;
        party.leader = &leader;
        ai.playerPullLeader_ = leader.GetGUID();
        ai.playerPullStartedMs_ = 27100;
        party.members = {&leader, &ai.tank, &healer, &damage, &secondDamage};
        Unit fourth{5};
        leader.attackers = {&ai.opener, &ai.add, &ai.otherAdd, &fourth};
        for (Unit* enemy : leader.attackers)
            enemy->victim = &leader;

        // Relative positions use the two recorded ranges. The other party positions are replay inputs.
        ai.opener.x = 18.0f;
        leader.x = -8.0f;
        leader.victim = &ai.opener; // 27.10 s, shot.
        ai.now = 27100;
        ai::Action select(nullptr, "select new target"), defend(&ai.add, "defend self");
        assert(allows(select) && !allows(defend));
        ai.values.current.value = &ai.opener; // 27.27 s, selected from 18 yards away.
        assert(ai.tank.GetExactDist(&ai.opener) == 18.0f);
        ai.tank.x = 2.0f; // 28.00 s, stopped outside melee reach.
        assert(ai.tank.GetExactDist(&ai.opener) == 16.0f);
        assert(!ai.tank.Unit::IsWithinMeleeRange(&ai.opener));

        for (unsigned ms : {28300u, 28500u, 29700u})
        {
            ai.now = ms;
            assert(!allows(select) && !allows(defend));
            assert(!CanEndCombat(&ai.tank));
        }
        ai.NotePlayerPullHit(&ai.add, true);
        assert(!allows(defend));
        ai.NotePlayerPullHit(&ai.opener, true);
        assert(allows(select) && allows(defend));
        assert(!CanEndCombat(&ai.tank));

        leader.x = 42.0f;
        assert(!CanEndCombat(&ai.tank));
        leader.x = 42.1f;
        assert(CanEndCombat(&ai.tank));
        leader.x = -8.0f;
        party.raid = true;
        assert(CanEndCombat(&ai.tank));
        party.raid = false;
        party.botLed = true;
        assert(CanEndCombat(&ai.tank));
        party.botLed = false;
        healer.friendly = true;
        healer.victim = &leader;
        leader.attackers = {&healer};
        assert(CanEndCombat(&ai.tank));
    }
    else if (pull == "taunt") // At +2 s, Taunt at +3.1 s, first damage at +4.3 s.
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
        ai.NotePlayerPullHit(&ai.opener, false);
        assert(allows(offTarget));
    }
    else if (pull == "boss")
    {
        ai.playerPullBossFight_ = true;
        arrive(2000);
        assert(allows(offTarget));
        ai.NotePlayerPullHit(&ai.opener, true);
        assert(ai.PlayerPullPriorityTarget(false) == &ai.opener);
        ai.NotePlayerPullHit(&ai.opener, false);
        assert(!ai.PlayerPullTarget());
    }
    else if (pull == "taunt-without-switching")
    {
        ai::CastSpellAction offTaunt(&ai.add, 1);
        ai::CastFuryTauntAction fury(&ai.add, 2);
        ai::Action chase(&ai.add, "reach melee");
        ai.add.victim = &ai.player;
        assert(!allows(offTaunt) && !allows(fury));
        arrive(2000);
        assert(allows(offTaunt) && allows(fury));
        assert(!allows(chase) && !allows(offTarget));
        ai.add.victim = &ai.tank;
        assert(!allows(offTaunt));
    }
    else if (pull == "ends")
    {
        ai.now = 7999;
        assert(!allows(offTarget));
        ai.now = 8000;
        assert(allows(offTarget) && ai.playerPullEnded_);
        ai.now = 2000;
        auto check = [&](bool& reason)
        {
            ai.playerPullEnded_ = false;
            ai.playerPullTarget_ = ai.opener.GetGUID();
            reason = true;
            assert(allows(offTarget) && ai.playerPullEnded_);
            reason = false;
            assert(allows(offTarget));
        };
        bool alive = ai.opener.alive;
        ai.opener.alive = false;
        ai.playerPullEnded_ = false;
        assert(allows(offTarget) && ai.playerPullEnded_);
        ai.opener.alive = alive;
        check(ai.opener.evading);
        check(ai.opener.charmed);
        check(party.raid);
        check(party.botLed);
        ai.playerPullEnded_ = false;
        PullStrategy* ordered = PullStrategy::Get(&ai);
        ordered->target = &ai.add;
        assert(!allows(offTarget) && !ai.playerPullEnded_);
        ordered->playerOrdered = true;
        assert(allows(offTarget) && ai.playerPullEnded_);
        ai.playerPullEnded_ = false;
        ordered->playerOrdered = false;
        ordered->commandActive = true;
        assert(allows(offTarget) && ai.playerPullEnded_);
    }
    else if (pull == "interrupt") // Another caster starts a cast during the opening.
    {
        arrive(2000);
        ai::CastInterruptAction kick(&ai.add, 3);
        assert(!allows(kick)); // No cast the interrupt rules want stopped.
        ai.add.casting = true;
        assert(allows(kick));
        assert(!allows(offTarget)); // Only the interrupt goes through.
        ai.values.current.value = &ai.add;
        ai.StartPlayerPullSwing();
        assert(ai.values.current.value == &ai.opener && ai.tank.victim == &ai.opener);
    }
    else if (pull == "shield") // Thorns or a block hurts the opener before the tank's own ability does.
    {
        arrive(2000);
        SpellInfo thorns, holyShield, ability;
        thorns.shield = true;
        holyShield.block = true;
        auto hit = [&](SpellInfo const& spell) {
            if (!IsAnswerDamage(&spell))
                ai.NotePlayerPullHit(&ai.opener, false);
        };
        hit(thorns);
        hit(holyShield);
        assert(!allows(offTarget));
        hit(ability);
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
        combat_end = function(COMBAT, "bool CombatEndTrigger::IsActive()")
        nearby = combat_end[combat_end.index("        if (TortoiseBots::aoe::PlayerLedDungeon(bot))"):
                            combat_end.index("        if (anyOrder)")]
        cpp.write_text("\n".join((
            STUBS.replace("@NEARBY_ATTACK_CHECK@", nearby),
            function(AI, "void PlayerbotAI::StartPlayerPullSwing()"),
            function(AI, "Unit* PlayerbotAI::PlayerPullPriorityTarget("),
            function(AI, "void PlayerbotAI::NotePlayerPullHit("),
            function(AI, "void PlayerbotAI::EndPlayerPull()"),
            function(AI, "Unit* PlayerbotAI::PlayerPullTarget()"),
            function(ENGINE, "bool PlayerOpeningAllowsAction(", "    "),
            function(SCRIPTS, "static bool IsAnswerDamage("),
            REPLAY,
        )))
        subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(cls.replay)], check=True)

    def test_taunt_pull(self):
        subprocess.run([self.replay, "taunt"], check=True)

    def test_orange_side_target_and_combat_survive_a_transient_refusal(self):
        subprocess.run([self.replay, "orange-side"], check=True)

    def test_stun_pull(self):
        subprocess.run([self.replay, "stun"], check=True)

    def test_boss_opening_starts_the_swing_without_locking_actions(self):
        subprocess.run([self.replay, "boss"], check=True)

    def test_switch_pull(self):
        subprocess.run([self.replay, "switch"], check=True)

    def test_taunt_without_switching(self):
        subprocess.run([self.replay, "taunt-without-switching"], check=True)

    def test_opening_ends_on_death_evade_charm_or_timeout_and_excludes_raids_and_bot_runs(self):
        subprocess.run([self.replay, "ends"], check=True)

    def test_interrupt_of_another_caster(self):
        subprocess.run([self.replay, "interrupt"], check=True)

    def test_damage_shield_is_not_the_first_ability(self):
        subprocess.run([self.replay, "shield"], check=True)


if __name__ == "__main__":
    unittest.main()
