"""A leader's logout leaves the existing dungeon fight with the party."""
from pathlib import Path
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[2]
MGR = (ROOT / "forever/src/TbBotMgr.cpp").read_text()
RUN = (ROOT / "forever/src/host/run/TbRun.cpp").read_text()
AI = (ROOT / "ai/playerbot/PlayerbotAI.cpp").read_text()
SPELLS = (ROOT / "forever/src/slice/SliceCharmYield.cpp").read_text()


def body(source, signature):
    start = source.index(signature)
    return source[start:source.index("\n}", start)]


class RunLeaderLogoutWiring(unittest.TestCase):
    def test_logout_keeps_the_fighting_brain_even_for_owned_bots(self):
        logout = body(MGR, "void BotMgr::OnPlayerLogout(")
        start = logout.find("DungeonPartyAttacked(bot.session->GetPlayer(), bot.masterFightHealth)")
        self.assertGreaterEqual(start, 0)
        self.assertLess(start, logout.index("if (bot.session->LogoutRequested() || bot.owned)"))
        defence = logout[start:logout.index("#endif", start)]
        self.assertIn("ClearMasterPointer()", defence)
        self.assertIn("bot.masterAway = true;", defence)
        self.assertIn("continue;", defence)
        self.assertNotIn("DropBrain", defence)

    def test_grace_waits_for_live_party_or_pet_attackers(self):
        self.assertGreaterEqual(MGR.find("bool DungeonPartyAttacked("), 0)
        fight = body(MGR, "bool DungeonPartyAttacked(")
        self.assertIn("member->FindMap() == bot->FindMap()", fight)
        self.assertIn("{member, member->GetPet()}", fight)
        away = body(MGR, "bool BotMgr::UpdateMasterAway(")
        self.assertIn("DungeonPartyAttacked(me, bot.masterFightHealth, &active)", away)
        self.assertLess(away.index("engine::Tick("), away.index("DropBrain(bot)"))
        self.assertLess(away.index("DropBrain(bot)"), away.index("bot.graceLeftMs > diff"))

    def test_tank_logout_during_the_gap_before_enemies_retarget(self):
        fight = body(MGR, "bool DungeonPartyAttacked(")
        self.assertIn("GetPvECombatRefs()", fight)
        self.assertIn("ref->GetOther(unit)", fight)
        self.assertIn("enemy->IsAlive()", fight)
        self.assertIn("IsInEvadeMode()", fight)
        self.assertNotIn("getAttackers()", fight)
        away = body(MGR, "bool BotMgr::UpdateMasterAway(")
        self.assertLess(away.index("DungeonPartyAttacked(me,"), away.index("5000"))
        self.assertLess(away.index("5000"), away.index("DropBrain(bot)"))
        self.assertNotIn("CombatStop", away)

    def test_only_active_fighting_can_hold_logout_past_thirty_seconds(self):
        away = body(MGR, "bool BotMgr::UpdateMasterAway(")
        fight = body(MGR, "bool DungeonPartyAttacked(")
        self.assertIn("!(master && bot.masterSeenGone)", away)
        self.assertIn("IsSuppressedFor(unit)", fight)
        self.assertIn("IsSuppressedFor(enemy)", fight)
        self.assertIn("attacking(unit, enemy) || attacking(enemy, unit)", fight)
        self.assertIn("TargetedMovementTargetCompat(enemy) == unit", fight)
        self.assertIn("spell->m_targets.GetUnitTargetGUID() == to->GetGUID()", fight)
        self.assertIn("active ? now : bot.masterFightQuietSince.value_or(now)", away)
        self.assertIn("(hasReference ? 30000u : 5000u)", away)

    def test_health_loss_between_sightings_only_counts_with_a_combat_reference(self):
        fight = body(MGR, "bool DungeonPartyAttacked(")
        self.assertIn("unit->GetHealth()", fight)
        self.assertIn("if (active && hasReference)", fight)
        self.assertIn("bot.masterFightHealth, &active", body(MGR, "bool BotMgr::UpdateMasterAway("))

    def test_party_combat_references_survive_the_tank_logout(self):
        fight = body(MGR, "bool DungeonPartyAttacked(") + "\n}\n"
        code = r'''
#include <cassert>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>
using uint32 = std::uint32_t;
using uint64 = std::uint64_t;
struct Map { bool IsDungeon() const { return true; } } dungeon;
enum { UNIT_STATE_MELEE_ATTACKING, BASE_ATTACK, RANGED_ATTACK };
enum { CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL, CURRENT_AUTOREPEAT_SPELL, SPELL_STATE_FINISHED };
struct Spell {
    int getState() const { return 0; }
    struct { int guid = 0; int GetUnitTargetGUID() const { return guid; } } m_targets;
};
struct Unit;
struct CombatReference {
    Unit* enemy;
    Unit* suppressed = nullptr;
    Unit* GetOther(Unit*) const { return enemy; }
    bool IsSuppressedFor(Unit* unit) const { return unit == suppressed; }
};
struct Unit {
    Unit* victim = nullptr;
    Unit* movingToward = nullptr;
    Spell* cast = nullptr;
    int guid = 0, attackTimer = 0;
    uint64 health = 100;
    bool inWorld = true, alive = true, evading = false, melee = false;
    std::map<int, CombatReference*> refs;
    Unit& GetCombatManager() { return *this; }
    auto const& GetPvECombatRefs() const { return refs; }
    bool IsInWorld() const { return inWorld; }
    bool IsAlive() const { return alive; }
    uint64 GetHealth() const { return health; }
    bool IsInMap(Unit* other) const { return inWorld && other->inWorld; }
    bool IsCreature() const { return true; }
    Unit* ToCreature() { return this; }
    bool IsInEvadeMode() const { return evading; }
    Unit* GetVictim() const { return victim; }
    bool HasUnitState(int) const { return melee; }
    bool IsWithinMeleeRange(Unit*) const { return melee; }
    int getAttackTimer(int) const { return attackTimer; }
    bool IsValidAttackTarget(Unit*) const { return true; }
    Spell* GetCurrentSpell(int type) const { return type == CURRENT_GENERIC_SPELL ? cast : nullptr; }
    int GetGUID() const { return guid; }
    bool isMoving() const { return movingToward != nullptr; }
};
Unit* TargetedMovementTargetCompat(Unit* unit) { return unit->movingToward; }
struct Group {
    struct MemberSlot { int guid; };
    std::vector<MemberSlot> slots;
    auto const& GetMemberSlots() const { return slots; }
};
struct Player : Unit {
    Group* party = nullptr;
    Unit* pet = nullptr;
    Group* GetGroup() const { return party; }
    Unit* GetPet() const { return pet; }
    Map* GetMap() const { return &dungeon; }
    Map* FindMap() const { return &dungeon; }
};
struct ObjectAccessor {
    static inline std::map<int, Player*> players;
    static Player* FindPlayer(int guid) { return players[guid]; }
};
''' + fight + r'''
int main()
{
    Group party{{{1}, {2}, {3}}};
    Player tank, fighter, healer;
    tank.party = fighter.party = healer.party = &party;
    Unit first, second, pet;
    fighter.pet = &pet;
    ObjectAccessor::players = {{1, &tank}, {2, &fighter}, {3, &healer}};
    first.victim = second.victim = &tank;
    CombatReference a{&first}, b{&second};
    fighter.refs[1] = &a;
    pet.refs[2] = &b;
    std::pair<uint64, uint32> health;
    assert(DungeonPartyAttacked(&healer, health));

    tank.inWorld = false;
    first.victim = second.victim = nullptr;
    bool active = false;
    assert(DungeonPartyAttacked(&healer, health, &active) && !active);
    first.victim = &fighter;
    assert(DungeonPartyAttacked(&healer, health, &active) && !active);
    first.melee = true;
    first.attackTimer = 2000;
    assert(DungeonPartyAttacked(&healer, health, &active) && active);
    first.alive = false;
    active = false;
    second.movingToward = &pet;
    assert(DungeonPartyAttacked(&healer, health, &active) && active);
    second.movingToward = nullptr;
    second.guid = 2;
    Spell cast;
    cast.m_targets.guid = second.guid;
    pet.cast = &cast;
    active = false;
    assert(DungeonPartyAttacked(&healer, health, &active) && active);
    pet.cast = nullptr;

    first.alive = true;
    first.melee = false;
    active = false;
    assert(DungeonPartyAttacked(&healer, health, &active) && !active);

    // An instant shot leaves no cast or swing to sample. Alternate between a follower and a pet.
    for (unsigned sec = 1; sec <= 90; ++sec)
    {
        if (sec <= 60)
            --(sec % 2 ? fighter.health : pet.health);
        active = false;
        assert(DungeonPartyAttacked(&healer, health, &active));
        assert(active == (sec <= 60));
    }
    // A pet sent away, or health lost by somebody without an enemy, is no fight.
    pet.alive = false;
    first.alive = true;
    first.melee = false;
    healer.health += 100;
    active = false;
    assert(DungeonPartyAttacked(&healer, health, &active) && !active);
    for (unsigned sec = 1; sec <= 40; ++sec)
    {
        --healer.health;
        active = false;
        assert(DungeonPartyAttacked(&healer, health, &active) && !active);
    }
    pet.alive = true;
    healer.health -= 100;
    active = false;
    assert(DungeonPartyAttacked(&healer, health, &active) && !active);

    first.alive = false;
    b.suppressed = &pet;
    --pet.health;
    active = false;
    assert(!DungeonPartyAttacked(&healer, health, &active) && !active);
    b.suppressed = nullptr;
    second.evading = true;
    assert(!DungeonPartyAttacked(&healer, health));
    pet.refs.clear();
    --pet.health;
    assert(!DungeonPartyAttacked(&healer, health, &active) && !active);
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            source, binary = Path(tmp) / 'logout.cpp', Path(tmp) / 'logout'
            source.write_text(code)
            built = subprocess.run(['g++', '-std=c++17', '-DTORTOISEBOTS_SLICE1=1', str(source), '-o', str(binary)],
                                   capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)

    def test_defence_reuses_direct_and_area_target_vetoes(self):
        defence = body(RUN, "bool AvoidHeldTarget(Player* bot")
        self.assertIn("MasterAway", defence)
        self.assertIn("!ai::TargetFightsGroup(bot,", defence)
        self.assertIn("MasterAway", body(AI, "bool PlayerbotAI::HeldRunTargetNear("))
        self.assertIn("MasterAway", body(SPELLS, "bool HeldBystanderBlocksSpell("))


if __name__ == "__main__":
    unittest.main()
