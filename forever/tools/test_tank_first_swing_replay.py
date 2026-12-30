"""Replay dungeon openings against the tank's arrival, targeting and combat checks."""
import pathlib
import subprocess
import tempfile
import unittest


ROOT = pathlib.Path(__file__).resolve().parents[2]
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
SCRIPTS = (ROOT / "forever/src/TbScripts.cpp").read_text()
ENGINE = (ROOT / "ai/playerbot/strategy/Engine.cpp").read_text()
TANK = (ROOT / "ai/playerbot/strategy/values/TankTargetValue.cpp").read_text()
COMBAT = (ROOT / "forever/src/host/TbHostPlayerDungeonCombat.cpp").read_text()


def function(source, signature, indent=""):
    start = source.index(signature)
    end = source.index(f"\n{indent}}}", start) + len(indent) + 2
    return source[start:end]


STUBS = r"""
#include <cassert>
#include <cmath>
#include <map>
#include <string_view>
#include <vector>
#include "forever/src/host/TbPlayerDungeonCombat.h"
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
    bool operator<(Guid other) const { return value < other.value; }
    void Clear() { value = 0; }
};

struct Player;
struct PlayerbotAI;
struct Unit
{
    int id = 0;
    Unit* victim = nullptr;
    bool isPlayer = false;
    bool casting = false;
    bool boss = false;
    bool moving = false;
    bool alive = true, evading = false;
    int instance = 1;
    float x = 0, y = 0, z = 0;
    Guid GetGUID() const { return {id}; }
    Unit* GetVictim() const { return victim; }
    Player* ToPlayer();
    Unit* ToCreature() { return isPlayer ? nullptr : this; }
    bool IsDungeonBoss() const { return boss; }
    bool IsAlive() const { return alive; }
    bool IsInEvadeMode() const { return evading; }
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
    bool IsMember(Guid guid) const;
};
Group party;

struct Player : Unit
{
    bool inReach = false, armed = false, facing = false;
    bool tank = false, healer = false, real = false;
    float health = 100.0f;
    Group* group = &party;
    std::vector<Unit*> attackers;
    Player() { isPlayer = true; }
    Group* GetGroup() const { return group; }
    float GetHealthPct() const { return health; }
    bool IsWithinMeleeRange(Unit*) const { return inReach; }
    bool IsWithinLOSInMap(Unit*, int) const { return true; }
    bool HasUnitState(int) const { return armed; }
    auto const& getAttackers() const { return attackers; }
};
Player* Unit::ToPlayer() { return isPlayer ? static_cast<Player*>(this) : nullptr; }
bool Group::IsMember(Guid guid) const
{
    for (Player* member : members)
        if (member->GetGUID() == guid)
            return true;
    return false;
}
auto const& LiveGroupMembers(Group* group) { return group->members; }

namespace TortoiseBots::aoe
{
    bool PlayerLedDungeon(Player* bot)
    {
        Group* group = bot->GetGroup();
        return group && !group->raid && !group->botLed && group->leader && group->leader->real;
    }
}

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
    bool PlayerOpeningNeedsContact(Unit*, Player*);
    Player* PlayerDungeonRealPlayer(PlayerbotAI*, Player* bot, bool) { return bot->GetGroup()->leader; }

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
    std::map<Guid, Guid> playerPullContacts_;
    Player* recentVictim = nullptr;
    bool playerPullChanged_ = false, waiting = false;
    unsigned now = 0;

    PlayerbotAI() { values.pick.value = &opener; }
    Player* GetBot() { return bot; }
    static bool IsTank(Player* member) { return member->tank; }
    bool IsRealPlayer(Unit* member) const { return static_cast<Player*>(member)->real; }
    static bool IsHeal(Player* member) { return member->healer; }
    Player* RecentPlayerChaseVictim(Unit const*) { return recentVictim; }
    Unit* PlayerPullTarget()
    {
        if (!playerPullTarget_.value || !ai::PlayerOpeningPriorityActive(0, now))
            return nullptr;
        PrunePlayerOpeningContacts();
        return &opener;
    }
    Unit* GetUnit(Guid guid)
    {
        for (Unit* unit : { &opener, &add, &otherAdd })
            if (unit->GetGUID() == guid)
                return unit;
        return nullptr;
    }
    void PrunePlayerOpeningContacts();
    bool PlayerOpeningAttackerInContact(Unit* enemy, Player* victim);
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
        party.members = {&leader, &ai.tank, &healer, &damage, &secondDamage};
        Unit fourth{5};
        leader.attackers = {&ai.opener, &ai.add, &ai.otherAdd, &fourth};
        for (Unit* enemy : leader.attackers)
            enemy->victim = &leader;

        // Relative positions use the two recorded ranges. The other party positions are replay inputs.
        ai.opener.x = 18.0f;
        leader.x = -8.0f;
        leader.victim = &ai.opener; // 27.10 s, shot.
        ai.values.current.value = &ai.opener; // 27.27 s, selected from 18 yards away.
        assert(ai.tank.GetExactDist(&ai.opener) == 18.0f);
        ai.tank.x = 2.0f; // 28.00 s, stopped outside melee reach.
        assert(ai.tank.GetExactDist(&ai.opener) == 16.0f);
        assert(!ai.tank.Unit::IsWithinMeleeRange(&ai.opener));

        tbhost::TankTargetGrace<Guid> grace;
        auto keeps = [&](unsigned ms) {
            return tbhost::PlayerTankTargetEligible(&ai, ai.values.current.value) &&
                grace.Keep(ai.values.current.value->GetGUID(), ms);
        };
        assert(keeps(28300)); // First recorded invalid target, with the party still under attack.
        assert(tbhost::PartyMemberUnderAttackNearby(&ai.tank));
        assert(keeps(28500) && keeps(29700));
        assert(keeps(31299) && !keeps(31300) && !keeps(31301));

        grace = {};
        assert(keeps(28300));
        ai.opener.evading = true;
        assert(!keeps(28301));
        ai.opener.evading = false;
        grace = {};
        assert(keeps(28300));
        ai.opener.alive = false;
        assert(!keeps(28301));
        assert(tbhost::PartyMemberUnderAttackNearby(&ai.tank)); // The other enemies still attack.
        ai.opener.alive = true;

        leader.x = 42.0f;
        assert(tbhost::PartyMemberUnderAttackNearby(&ai.tank));
        leader.x = 42.1f;
        assert(!tbhost::PartyMemberUnderAttackNearby(&ai.tank));
        leader.x = -8.0f;
        party.raid = true;
        assert(!tbhost::PlayerTankTargetEligible(&ai, &ai.opener));
        assert(!tbhost::PartyMemberUnderAttackNearby(&ai.tank));
        party.raid = false;
        party.botLed = true;
        assert(!tbhost::PlayerTankTargetEligible(&ai, &ai.opener));
        assert(!tbhost::PartyMemberUnderAttackNearby(&ai.tank));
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
        ai.NotePlayerPullHit(&ai.opener);
        assert(allows(offTarget));
    }
    else if (pull == "rescue") // A boss held during the opening, an add on the healer or the player.
    {
        arrive(2000);
        Player healer, leader, damage;
        healer.healer = true;
        leader.real = true;
        ai::CastSpellAction rescue(&ai.add, 1), challenge(&ai.opener, 1);
        ai::CastFuryTauntAction fury(&ai.add, 2);
        assert(!allows(rescue)); // It hits nobody.
        ai.add.victim = &ai.tank;
        assert(!allows(rescue));
        ai.add.victim = &damage; // Nobody needs rescue: a damage dealer bot is neither healer nor player.
        assert(!allows(rescue) && !allows(fury) && !allows(challenge));
        ai.add.victim = &healer;
        assert(allows(rescue) && allows(fury));
        assert(!allows(offTarget)); // Plain damage still waits.
        Group otherParty;
        healer.group = &otherParty;
        assert(!allows(rescue));
        ai.add.victim = &leader;
        assert(allows(rescue) && allows(fury));
        leader.tank = true;
        assert(!allows(rescue));
        // He goes on with the player's target.
        ai.values.current.value = &ai.add;
        ai.StartPlayerPullSwing();
        assert(ai.values.current.value == &ai.opener && ai.tank.victim == &ai.opener);
    }
    else if (pull == "approaching-add")
    {
        Player leader;
        leader.real = true;
        leader.id = 5;
        leader.x = -788.0f;
        leader.y = 420.0f;
        leader.z = -272.0f;
        ai.add.victim = ai.opener.victim = &leader;
        ai.add.x = -807.5f;
        ai.add.y = 422.7f;
        ai.add.z = -271.8f;
        ai.opener.x = -809.1f;
        ai.opener.y = 421.3f;
        ai.opener.z = -271.8f;
        ai.add.moving = true;
        ai.now = 1820;
        ai::CastSpellAction offTargetTaunt(&ai.add, 1);
        assert(!allows(offTargetTaunt));
        assert(allows(taunt));

        ai.opener.boss = true;
        assert(allows(offTargetTaunt));
        ai.opener.boss = false;
        party.raid = true;
        assert(allows(offTargetTaunt));
        party.raid = false;
        leader.health = 50.0f;
        assert(allows(offTargetTaunt));
        leader.health = 100.0f;

        assert(!allows(offTargetTaunt));

        ai.add.casting = true;
        assert(allows(offTargetTaunt));
        ai.add.casting = false;
        assert(allows(offTargetTaunt));
        ai.add.victim = &ai.tank;
        assert(!allows(offTargetTaunt));
        ai.add.victim = &leader;
        ai.recentVictim = &leader;
        assert(allows(offTargetTaunt));
        ai.recentVictim = nullptr;
        ai.add.victim = &ai.tank;
        assert(!allows(offTargetTaunt));
        ai.add.victim = &leader;
        automatic.ordered = true;
        assert(allows(offTargetTaunt));
    }
    else if (pull == "officer")
    {
        // Anvilrage Officer (8895) stands to shoot (15620, 2–4 s between casts).
        Player leader;
        leader.real = true;
        leader.id = 5;
        ai.add.x = 25.0f;
        ai.add.victim = &leader;
        ai::CastSpellAction offTargetTaunt(&ai.add, 1);
        ai.now = 2000;
        assert(allows(offTargetTaunt)); // Idle-pack avoidance off, so no recorded hit.
        ai.add.casting = true;
        ai.now = 3000;
        assert(allows(offTargetTaunt));
        ai.add.casting = false;
        ai.now = 3100;
        assert(allows(offTargetTaunt));
        ai.recentVictim = &leader;
        ai.now = 4900;
        assert(allows(offTargetTaunt)); // Idle-pack avoidance on, after impact.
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
                ai.NotePlayerPullHit(&ai.opener);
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
        cpp.write_text("\n".join((
            STUBS,
            function(AI, "void PlayerbotAI::StartPlayerPullSwing()"),
            function(AI, "Unit* PlayerbotAI::PlayerPullPriorityTarget()"),
            function(AI, "void PlayerbotAI::NotePlayerPullHit("),
            function(TANK, "bool ai::PlayerOpeningNeedsContact("),
            function(AI, "void PlayerbotAI::PrunePlayerOpeningContacts()"),
            function(AI, "bool PlayerbotAI::PlayerOpeningAttackerInContact("),
            function(ENGINE, "bool PlayerOpeningTauntRescues(", "    "),
            function(ENGINE, "bool PlayerOpeningAllowsAction(", "    "),
            function(SCRIPTS, "static bool IsAnswerDamage("),
            function(COMBAT, "bool tbhost::PlayerTankTargetEligible("),
            function(COMBAT, "bool tbhost::PartyMemberUnderAttackNearby("),
            REPLAY,
        )))
        subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(cls.replay)], check=True)

    def test_taunt_pull(self):
        subprocess.run([self.replay, "taunt"], check=True)

    def test_orange_side_target_and_combat_survive_a_transient_refusal(self):
        subprocess.run([self.replay, "orange-side"], check=True)

    def test_stun_pull(self):
        subprocess.run([self.replay, "stun"], check=True)

    def test_switch_pull(self):
        subprocess.run([self.replay, "switch"], check=True)

    def test_taunt_off_a_healer_or_a_player(self):
        subprocess.run([self.replay, "rescue"], check=True)

    def test_approaching_add_does_not_spend_the_first_taunt(self):
        subprocess.run([self.replay, "approaching-add"], check=True)

    def test_stationary_officer_can_be_taunted_between_shots(self):
        subprocess.run([self.replay, "officer"], check=True)

    def test_interrupt_of_another_caster(self):
        subprocess.run([self.replay, "interrupt"], check=True)

    def test_damage_shield_is_not_the_first_ability(self):
        subprocess.run([self.replay, "shield"], check=True)


if __name__ == "__main__":
    unittest.main()
