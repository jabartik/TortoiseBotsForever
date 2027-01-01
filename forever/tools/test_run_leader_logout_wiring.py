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
        start = logout.find("DungeonPartyAttacked(bot.session->GetPlayer())")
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
        self.assertIn("attacked(member->GetPet())", fight)
        away = body(MGR, "bool BotMgr::UpdateMasterAway(")
        self.assertIn("DungeonPartyAttacked(me)", away)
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
        self.assertLess(away.index("DungeonPartyAttacked(me) ? std::nullopt"), away.index("5000"))
        self.assertLess(away.index("5000"), away.index("DropBrain(bot)"))
        self.assertNotIn("CombatStop", away)

    def test_party_combat_references_survive_the_tank_logout(self):
        fight = body(MGR, "bool DungeonPartyAttacked(") + "\n}\n"
        code = r'''
#include <cassert>
#include <map>
#include <vector>
struct Map { bool IsDungeon() const { return true; } } dungeon;
struct Unit;
struct CombatReference {
    Unit* enemy;
    Unit* GetOther(Unit*) const { return enemy; }
};
struct Unit {
    Unit* victim = nullptr;
    bool inWorld = true, alive = true, evading = false;
    std::map<int, CombatReference*> refs;
    Unit& GetCombatManager() { return *this; }
    auto const& GetPvECombatRefs() const { return refs; }
    bool IsInWorld() const { return inWorld; }
    bool IsAlive() const { return alive; }
    bool IsInMap(Unit* other) const { return inWorld && other->inWorld; }
    bool IsCreature() const { return true; }
    Unit* ToCreature() { return this; }
    bool IsInEvadeMode() const { return evading; }
};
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
    assert(DungeonPartyAttacked(&healer));

    tank.inWorld = false;
    first.victim = second.victim = nullptr;
    assert(DungeonPartyAttacked(&healer));
    first.victim = &fighter;
    assert(DungeonPartyAttacked(&healer));
    first.alive = false;
    assert(DungeonPartyAttacked(&healer));
    second.evading = true;
    assert(!DungeonPartyAttacked(&healer));
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            source, binary = Path(tmp) / 'logout.cpp', Path(tmp) / 'logout'
            source.write_text(code)
            built = subprocess.run(['g++', '-std=c++17', str(source), '-o', str(binary)],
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
