#!/usr/bin/env python3
"""Wiring and behaviour checks for creature charm in a player-led dungeon."""
import re
import shutil
import subprocess
import tempfile
import unittest
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def body(path, signature):
    source = (ROOT / path).read_text(encoding="utf-8")
    match = re.search(r"^( *)" + re.escape(signature) + r"[^;{}]*\{\n(.*?)^\1\}", source, re.M | re.S)
    return match.group(2) if match else ""


class PlayerLedCharmWiring(unittest.TestCase):
    def test_scope_uses_live_party_and_existing_return_wait(self):
        scope = body("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::PlayerLedCharmProtection() const")
        self.assertIn("PlayerLedCharmProtectionFor(", scope)
        self.assertIn("member->FindMap() != map", scope)
        self.assertIn("HasNetworkTransportCompat(member->GetSession())", scope)
        self.assertIn("HoldsDungeonExit(member, leaderGuid)", scope)
        self.assertIn("DungeonReleaseCopy(leader, map)", scope)
        map_change = body("forever/src/host/TbHostAbandoned.cpp", "void OnPlayerMapChanged(Player* player)")
        self.assertIn("DungeonReleaseCopy(player)", map_change)

    def test_damage_break_uses_existing_party_rules(self):
        scope = body("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::PlayerLedCharmProtection() const")
        self.assertIn("LiveGroupMembers(group)", scope)
        self.assertIn("HeldCharmBreakBelowPct", scope)
        area = body("forever/src/slice/SliceCharmYield.cpp", "const CharmedAllyCache& CharmedAllies(")
        self.assertIn("t_charmedAllies.playerLed = ai->PlayerLedCharmProtection()", area)
        hold = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateCharmedAllyAttackHold()")
        self.assertIn("if (!playerLed && targetGuid.IsPlayer())", hold)

    def test_charm_during_swing(self):
        hold = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateCharmedAllyAttackHold()")
        self.assertIn("PlayerLedCharmedAlly(victim, bot)", hold)
        self.assertIn("bot->AttackStop();", hold)
        self.assertIn("protectedVictim && (melee || (repeat && targetGuid.IsEmpty()))", hold)
        for slot in ("CURRENT_MELEE_SPELL", "CURRENT_AUTOREPEAT_SPELL"):
            self.assertIn(slot, hold)
        self.assertIn("bot->InterruptSpell(slot)", hold)

    def test_multi_target_shot_beside_creature(self):
        area = body("forever/src/slice/SliceCharmYield.cpp", "bool BlocksAreaSpell(")
        self.assertIn("GuardedAreaOf(info, areaAtTarget, areaRadius, reach)", area)
        self.assertIn("CharmedAllyRunningAreaReaches", area)
        self.assertIn("target->GetPositionX()", area)
        hook = body("forever/src/TbScripts.cpp", "void OnDamage(Unit* attacker, Unit* victim, uint32& damage)")
        self.assertIn("FilterPlayerLedCharmDamage(attacker, victim, damage)", hook)
        damage = body("forever/src/host/TbHostBehaviourFeed.cpp", "void FilterPlayerLedCharmDamage(")
        self.assertIn("PlayerLedCharmedAlly(victim, bot)", damage)
        self.assertIn("damage = 0", damage)

    def test_charm_ends_and_pet_stance_returns(self):
        ally = body("ai/playerbot/strategy/values/AttackersValue.cpp", "bool AttackersValue::PlayerLedCharmedAlly(")
        self.assertIn("CreatureCharmGuid(target)", ally)
        self.assertIn("CreatureCharmGuid(member)", ally)
        self.assertIn("member->GetGroup() != bot->GetGroup()", ally)
        scope = body("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::PlayerLedCharmProtection() const")
        self.assertIn("IsNonRaidDungeon()", scope)
        self.assertIn("bot->duel", scope)
        self.assertIn("BotLedRunLeadOfParty(bot).IsEmpty()", scope)
        self.assertIn("GetLeaderGUID()", scope)
        pets = body("ai/playerbot/PlayerbotAI.cpp", "void PlayerbotAI::UpdateCharmedAllyPetHold()")
        self.assertIn("PlayerLedCharmProtection()", pets)
        self.assertIn("charmHoldActive_ = false", pets)

    def test_charmed_bot_yields_in_both_engines(self):
        for update in ("bool PlayerbotAI::UpdateAIReaction(", "void PlayerbotAI::UpdateAIInternal("):
            engine = body("ai/playerbot/PlayerbotAI.cpp", update)
            self.assertIn("PlayerLedCharmProtection()", engine)
            self.assertIn("CreatureCharmYields", engine)


CHARM_FIXTURE = r"""
#include "playerbot/CharmYieldPolicy.h"
#include <cassert>

struct ObjectGuid
{
    enum Kind { Empty, Creature, Player } kind = Empty;
    bool IsEmpty() const { return kind == Empty; }
    bool IsPlayer() const { return kind == Player; }
    bool IsCreatureOrVehicle() const { return kind == Creature; }
};
struct Map
{
    bool IsNonRaidDungeon() const { return true; }
    bool Instanceable() const { return true; }
};
struct Session
{
    bool bot = false;
    bool IsBot() const { return bot; }
};
bool HasNetworkTransportCompat(Session* session) { return session && !session->IsBot(); }

struct Unit;
using Player = Unit;
struct Group
{
    std::vector<Player*> members;
    ObjectGuid GetLeaderGUID() const { return {ObjectGuid::Player}; }
};
struct Unit
{
    Group* group;
    Map* map;
    Session* session;
    ObjectGuid charmer;
    std::uint32_t aura = 0;
    std::uint32_t health = 100;
    bool duel = false;
    bool IsAlive() const { return health != 0; }
    bool IsInWorld() const { return true; }
    bool InBattleground() const { return false; }
    bool IsPlayer() const { return true; }
    bool IsPet() const { return false; }
    Map* FindMap() const { return map; }
    Group* GetGroup() const { return group; }
    Session* GetSession() const { return session; }
    ObjectGuid GetCharmerGUID() const { return charmer; }
    bool HasAura(std::uint32_t spellId) const { return aura == spellId; }
    Player* ToPlayer() { return this; }
    Unit* GetOwner() { return nullptr; }
    Player* GetCharmerOrOwnerPlayerOrPlayerItself() { return nullptr; }
};
namespace ObjectAccessor
{
    Player* leader;
    Player* FindPlayer(ObjectGuid guid) { return guid.IsPlayer() ? leader : nullptr; }
}
namespace TortoiseBots
{
struct BotMgr
{
    static BotMgr& Instance() { static BotMgr manager; return manager; }
    static bool DungeonReleaseCopy(Player*, Map*) { return false; }
    bool HoldsDungeonExit(Player const*, ObjectGuid) const { return false; }
};
}
namespace TortoiseBots::BotCommands
{
    ObjectGuid BotLedRunLeadOfParty(Player*) { return {}; }
}
std::vector<Player*> const& LiveGroupMembers(Group* group) { return group->members; }
struct PlayerbotAI
{
    Player* bot;
    bool PlayerLedCharmProtection() const;
};
struct PlayerbotAIStorage
{
    PlayerbotAI* brain = nullptr;
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
    PlayerbotAI* GetAI(Player* bot) { return brain && brain->bot == bot ? brain : nullptr; }
};
namespace ai
{
    struct AttackersValue
    {
        static bool PlayerLedCharmedAlly(Unit*, Player*);
        static bool CharmedAllyDamageBreakOpen(Unit*, Player*);
        static bool CharmBreakAttackerRole(Player*, Player*) { return true; }
        static Player* CharmedAllyDamageBreakSoleAttacker(Unit*, Player* bot) { return bot; }
    };
}
using ai::AttackersValue;
std::uint32_t CharmerAuraBreakBelowPct(Player* ally) { return ai::CharmBreakBelowPct(ally->aura); }
std::uint32_t UnitHealthPct(Player* ally) { return ally->health; }
std::uint32_t CountExpectedDamageDealers(Group*, Player*) { return 1; }
std::uint32_t CharmedAllyPendingDamagePct(Player*, Player*) { return 0; }
"""

CHARM_CASES = r"""
int main()
{
    Map dungeon, otherInstance;
    Group group;
    Session playerSession, botSession{true};
    Player leader{&group, &dungeon, &playerSession, {ObjectGuid::Creature}};
    Player bot{&group, &dungeon, &botSession, {}};
    group.members = {&leader, &bot};
    ObjectAccessor::leader = &leader;
    PlayerbotAI brain{&bot};
    PlayerbotAIStorage::Instance().brain = &brain;

    auto damageAfterHook = [&] {
        std::uint32_t damage = 50;
        FilterPlayerLedCharmDamage(&bot, &leader, damage);
        return damage;
    };
    leader.aura = 17244;
    assert(!brain.PlayerLedCharmProtection());
    assert(AttackersValue::CharmedAllyDamageBreakOpen(&leader, &bot));
    assert(damageAfterHook() == 50);
    leader.health = 25;
    assert(AttackersValue::CharmedAllyDamageBreakOpen(&leader, &bot));
    leader.health = 24;
    assert(!AttackersValue::CharmedAllyDamageBreakOpen(&leader, &bot));

    leader.aura = 7645;
    leader.health = 100;
    assert(brain.PlayerLedCharmProtection());
    assert(!AttackersValue::CharmedAllyDamageBreakOpen(&leader, &bot));
    assert(damageAfterHook() == 0);
    leader.charmer = {};
    assert(damageAfterHook() == 50);
    leader.charmer = {ObjectGuid::Creature};
    leader.session = &botSession;
    assert(!brain.PlayerLedCharmProtection());
    leader.session = &playerSession;
    leader.map = &otherInstance;
    assert(!brain.PlayerLedCharmProtection());
}
"""


class PlayerLedCharmBehaviour(unittest.TestCase):
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_damage_break_and_ordinary_charm(self):
        attackers = "ai/playerbot/strategy/values/AttackersValue.cpp"
        functions = (
            ("ai/playerbot/PlayerbotAI.cpp", "bool PlayerbotAI::PlayerLedCharmProtection() const"),
            (attackers, "static ObjectGuid CreatureCharmGuid(Unit const* unit)"),
            (attackers, "bool AttackersValue::PlayerLedCharmedAlly(Unit* target, Player* bot)"),
            (attackers, "bool AttackersValue::CharmedAllyDamageBreakOpen(Unit* target, Player* player)"),
            ("forever/src/host/TbHostBehaviourFeed.cpp",
             "void FilterPlayerLedCharmDamage(Unit* attacker, Unit* victim, std::uint32_t& damage)"),
        )
        source = [CHARM_FIXTURE]
        for path, signature in functions:
            implementation = body(path, signature)
            self.assertTrue(implementation, signature)
            source.append(f"{signature}\n{{\n{implementation}}}\n")
        source.append(CHARM_CASES)
        with tempfile.TemporaryDirectory(prefix="player-led-charm-") as folder:
            cpp = Path(folder) / "test.cpp"
            exe = Path(folder) / "test"
            cpp.write_text("".join(source), encoding="utf-8")
            build = subprocess.run(["g++", "-std=c++17", "-I", str(ROOT / "ai"), str(cpp), "-o", str(exe)],
                                   capture_output=True, text=True)
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([str(exe)], capture_output=True, text=True, cwd=folder)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)


if __name__ == "__main__":
    unittest.main()
