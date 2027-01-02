#!/usr/bin/env python3
"""The player-tank guide's hold through the real action choice: compile SliceCharmYield.cpp's guide block (GuideHoldVeto and what it
calls) and the real rule (TbRunGuidePure.h) against small action and world doubles, and play the fights of the first live test
(player-guide-1, 2026-12-24, Scarlet Armory), where the bots harmed enemies before the player had hit them."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
SRC = (ROOT / 'forever/src/slice/SliceCharmYield.cpp').read_text()
RUN = (ROOT / 'forever/src/host/run/TbRun.cpp').read_text()


def span(text, start, end):
    begin = text.index(start)
    return text[begin:text.index(end, begin)]


class GuideHold(unittest.TestCase):
    def test_every_way_out_reads_the_hold(self):
        for needed in ('return CharmedAllyVeto(ai, bot, action) || GuideHoldVeto(ai, bot, action) ? 0.0f : 1.0f;',
                       'if (GuideHoldsSpell(ai, spellId, target, nullptr))', 'GuideHoldsSpell(ai, spellId, nullptr, dst) ||'):
            self.assertIn(needed, SRC)
        # the melee swing and the pet; not the wait-for-attack multiplier, which would stop potions and stepping out too
        attack = (ROOT / 'ai/playerbot/strategy/actions/AttackAction.cpp').read_text()
        self.assertEqual(attack.count('WaitForAttackStrategy::ShouldWait(ai) || GuideHoldsTarget(ai)'), 2)
        pick = (ROOT / 'ai/playerbot/strategy/values/DpsTargetValue.cpp').read_text()
        self.assertEqual(pick.count('return ai::GuidePick(ai, bot, guide, raidGuide);'), 1)
        self.assertEqual(pick.count('return pick(ai::GuidePick(ai, bot, guide, raidGuide), '
                                    'targetchange::TargetPick::Guide);'), 1)
        self.assertIn('return GuidePickTarget(ai, bot, player, raid);', SRC)
        self.assertIn('ai::GuideStopHeld(this);', (ROOT / 'ai/playerbot/PlayerbotAI.cpp').read_text())
        self.assertIn('NotePlayerHit(', (ROOT / 'forever/src/host/TbHostBehaviourFeed.cpp').read_text())
        run = (ROOT / 'forever/src/host/run/TbRun.cpp').read_text()
        self.assertIn('hurtlog::WatchPlayer(', run)
        self.assertIn('guide::ForgetHits(', run)
        self.assertIn('hurtlog::ForgetPlayerHits(', run)
        self.assertIn('if (!rec || !rec->pl.guide || Ended(*rec))', run)
        self.assertIn('GuideRosterBot(*rec, guid, bot->GetGroup())', run)

    def test_raid_tank_picks_from_the_guide_after_explicit_orders(self):
        source = (ROOT / 'ai/playerbot/strategy/values/TankTargetValue.cpp').read_text()
        tank = source[source.index('Unit* TankTargetValue::Calculate()'):]
        guided = 'return pick(ai::GuidePick(ai, bot, guide, true), targetchange::TargetPick::Guide);'
        self.assertIn(guided, tank)
        self.assertLess(tank.index('GetExplicitAttackTarget()'), tank.index(guided))
        self.assertLess(tank.index('playerTankGuideRaid &&'), tank.index(guided))

    def test_sealed_room_guardians_bypass_the_shared_hold(self):
        hold = span(SRC, 'bool GuideHoldsUnit(', 'bool GuideHoldsArea(')
        exception = 'if (!raid && ai::SideRoomPlayerGuardian(ai, bot, unit))\n        return false;'
        self.assertIn(exception, hold)
        self.assertLess(hold.index('GuideControlled(ai, unit)'), hold.index(exception))
        self.assertLess(hold.index(exception), hold.index('GuideEnemyOf(bot, player, unit)'))
        for function, end in (('bool GuideHoldVeto(', 'Unit* GuidePickTarget('),
                              ('Unit* GuidePickTarget(', 'bool SpellIsCleaveToggle('),
                              ('bool GuideHoldsSpell(', 'bool HeldBystanderInTotemReach(')):
            self.assertIn('GuideHoldsUnit(', span(SRC, function, end))

    def test_the_live_fights(self):
        harmful = span(SRC, 'bool IsHarmfulTargetedAction(Action* action)', '// Mechanics that make a cast control')
        cleave = span(SRC, 'bool IsCleaveToggleAction(Action* action)', '// Whether a single-target action hurts')
        hold = span(SRC, 'gd::Enemy GuideEnemyOf(', 'bool SpellIsCleaveToggle(')
        taunt = span(SRC, 'bool GuideRaidTauntHeld(', '// The cast gate,')
        rescuer = span(RUN, 'bool GuideNearestMelee(', 'bool RunnerGuardOfMember(')
        code = r'''
#include "host/run/TbRunGuidePure.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <string>
#include <tuple>
#include <vector>
namespace gd = TortoiseBots::run::guide;
struct Player;
struct Group {
    struct MemberSlot { Player* guid; };
    std::vector<MemberSlot> members;
    std::vector<MemberSlot> const& GetMemberSlots() const { return members; }
} group;
struct Unit {
    std::uint64_t id = 0; Unit* victim = nullptr; std::map<Unit const*, float> threat; float x = 0;
    std::uint32_t health = 100;
    std::uint32_t GetHealth() const { return health; }
    float GetHealthPct() const { return static_cast<float>(health); }
    Player* ToPlayer() { return player; }
    Player* player = nullptr;
    bool alive = true;
    bool IsPlayer() const { return false; } bool IsAlive() const { return alive; } Unit* GetVictim() const { return victim; }
    bool IsInMap(Unit*) const { return true; }
    float GetDistance(Unit* unit) const { return std::abs(x - unit->x); }
    float GetDistance(float centre, float, float) const { return std::abs(x - centre); }
};
struct Player : Unit {
    Player() { player = this; }
    bool IsValidAttackTarget(Unit* u) const { return u->id < 100; }
    Group* GetGroup() const { return &group; }
    bool healer = false, isBot = false, tanks = false;
    Player* GetGUID() { return this; }
    std::vector<Unit*> incoming;
    std::vector<Unit*> const& getAttackers() const { return incoming; }
};
namespace TortoiseBots {
struct BotMgr {
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool IsBot(Player* guid) const { return guid->isBot; }
};
}
struct ThreatValue { static float GetThreat(Player* who, Unit* u) { return u->threat[who]; } };
struct PlayerbotAI {
    static bool melee, tank;
    static Player* asker;      // `tank` is the role of the asking bot; anybody else by `tanks`
    static bool IsRanged(Player*) { return !melee; }
    static bool IsHeal(Player* who) { return who->healer; }
    static bool IsTank(Player* who) { return who == asker ? tank : who->tanks; }
};
bool PlayerbotAI::melee = false; bool PlayerbotAI::tank = false; Player* PlayerbotAI::asker = nullptr;
struct PlayerbotAIStorage {
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
    PlayerbotAI* GetAI(Player*) { static PlayerbotAI ai; return &ai; }
};
struct Action {
    Unit* target = nullptr; std::string name, targetName = "current target"; bool area = false;
    virtual ~Action() = default;
    Unit* GetTarget() { return target; } std::string const& GetName() const { return name; } std::string GetTargetName() { return targetName; }
};
struct CastSpellAction : Action {};
struct CastHealingSpellAction : CastSpellAction {};
struct CastBuffSpellAction : CastSpellAction {};
struct CastProtectSpellAction : CastSpellAction {};
struct CurePartyMemberAction : CastSpellAction {};
struct CastCrowdControlSpellAction : CastSpellAction {};
struct AttackAction : Action {};
struct ReachTargetAction : Action {};
gd::HitLog hits; std::uint32_t now = 0; std::uint32_t weakMs = 0; bool nearest = true; bool guided = true;
bool raidGuide = false; unsigned nearestReads = 0;
Player player;
std::vector<Unit*> area;
std::map<Unit*, std::uint32_t> weakBy; Unit* ordered = nullptr; Unit* selected = nullptr; std::vector<Unit*> attackers;
namespace TortoiseBots { namespace run {
Player* GuidePlayerOf(Player* bot, bool* raid = nullptr) {
    if (raid)
        *raid = raidGuide;
    return guided && (raidGuide || std::abs(player.x - bot->x) <= gd::kPlayerAwayYd) ? &player : nullptr;
}
bool GuideHitSince(Player*, Unit* u, std::uint32_t& since) { return hits.Since(1, u->id, now, since); }
std::uint32_t GuideOnWeakMs(Player*, Unit* u) { return weakBy.count(u) ? weakBy[u] : weakMs; }
struct RunRec { bool guideRaid = false; };
RunRec const* GuideRunOfBot(Player*) { static RunRec rec; rec.guideRaid = raidGuide; return &rec; }
bool GuideRosterBot(RunRec const&, Player* member, Group const*) { return member->isBot; }
Player* InWorld(Player* member) { return member; }
''' + rescuer.replace('GuideNearestMelee', 'NearestRescuer') + r'''
bool GuideNearestMelee(Player* bot, Unit* unit) {
    ++nearestReads;
    return group.members.empty() ? nearest : NearestRescuer(bot, unit);
}
} }
Unit* sealedGuardian = nullptr;
namespace ai {
bool SideRoomPlayerGuardian(PlayerbotAI*, Player*, Unit* unit) { return unit && unit == sealedGuardian; }
}
bool IsAreaDamageAction(PlayerbotAI*, Action* a) { return a && a->area; }
Unit* marked = nullptr; Unit* sheep = nullptr;
bool GuideOrdered(PlayerbotAI*, Player*, Unit* u, bool control) { return u == ordered || (control && u == sheep); }
bool GuideControlled(PlayerbotAI*, Unit* u) { return u == marked; }
Unit* GuideSelected(PlayerbotAI*, Player*) { return selected; }
std::vector<Unit*> GuideAttackers(PlayerbotAI*, Player*) { return attackers; }
std::vector<Unit*> GuideEnemiesAround(PlayerbotAI*, Player*, float, float, float, float) { return area; }
struct Where { float GetPositionX() const { return 0; } };
static float const kCharmedAllyAreaYd = 10.0f;
static float const kCcAreaGuardMarginYd = 1.0f;
enum { SPELL_EFFECT_ATTACK_ME, SPELL_AURA_MOD_TAUNT };
struct SpellInfo {
    bool effect = false, aura = false, area = false;
    bool HasEffect(int) const { return effect; }
    bool HasAura(int) const { return aura; }
};
bool EnemyAreaOf(SpellInfo const* spell, bool&, float& radius) { radius = 10.0f; return spell->area; }
bool IsEnemyAreaSpell(SpellInfo const* spell) { return spell->area; }
''' + harmful + cleave + (hold + taunt).replace('GetPositionX()', 'x').replace('GetPositionY()', 'x').replace(
            'GetPositionZ()', 'x') + r'''
static int fails = 0;
#define CHECK(c) do { if (!(c)) { ++fails; std::printf("FAIL %d: %s\n", __LINE__, #c); } } while (0)
// Times are seconds past 07:08:00 (or 07:09:00) of the live log, in ms.
int main()
{
    PlayerbotAI ai; Player bot; Unit a, b; a.id = 1; b.id = 2;
    PlayerbotAI::asker = &bot;
    CastSpellAction nova; nova.name = "frost nova"; nova.area = true; nova.targetName = "self target";
    CastSpellAction single; single.name = "frostbolt"; single.target = &a;
    CastSpellAction volley; volley.name = "volley"; volley.area = true; volley.target = &a;
    AttackAction melee; melee.name = "melee"; melee.target = &a;
    ReachTargetAction reach; reach.name = "reach melee"; reach.target = &a;
    area = { &a, &b };
    auto const held = [&](Action& action) { return GuideHoldVeto(&ai, &bot, &action); };
    // walk-in 07:08:17: Frost Nova 17.2, rogue 18.8, priest 18.9; his first hit 23.9
    a.victim = &bot; a.threat[&bot] = 50;
    now = 17200; CHECK(held(nova));
    now = 18800; CHECK(held(melee)); CHECK(held(reach));
    now = 18900; CHECK(held(single));
    hits.Note(1, a.id, 23900); a.victim = &player; a.threat[&player] = 30; a.threat[&bot] = 50;
    now = 24500; CHECK(held(single));            // 0.6 s after his hit, the bot still has more threat
    a.threat[&bot] = 0;
    now = 24500; CHECK(!held(single));           // it looks at him and he has more threat: free at once
    now = 25900; CHECK(!held(single)); CHECK(!held(melee));
    CHECK(held(nova));                           // b is not hit: no area spell reaches it
    // Battle Stance 07:09:15: rogue 18.2, Multi-Shot 21.1, Frostbolt 21.6, priest 22.1; his first hit 24.7
    hits = gd::HitLog(); a.victim = &bot; a.threat.clear(); a.threat[&bot] = 10; CastSpellAction multi = volley; multi.name = "multi-shot";
    now = 18200; CHECK(held(melee));
    now = 21100; CHECK(held(multi));
    now = 21600; CHECK(held(single));
    now = 22100; CHECK(held(single));
    // Volley 1.3 s after his first hit, two enemies he touched 5 and 11 s later
    hits.Note(1, a.id, 24700); a.victim = &bot; a.threat[&player] = 20; a.threat[&bot] = 0;
    now = 26000; CHECK(held(volley));            // b not hit
    hits.Note(1, b.id, 24700 + 5000); b.victim = &bot;
    now = 24700 + 5500; CHECK(held(volley));     // b hit 0.5 s ago
    now = 24700 + 7000; CHECK(!held(volley));    // both are his
    // an enemy he never touched stays on the healer: single targets after 3 s, no area
    hits = gd::HitLog(); weakMs = 2900; now = 60000; CHECK(held(single));
    weakMs = 3100; CHECK(!held(single)); CHECK(held(volley));
    PlayerbotAI::melee = true; nearest = false; CHECK(held(melee)); nearest = true; CHECK(!held(melee));
    PlayerbotAI::melee = false; weakMs = 0;
    // the target choice: he selects an enemy he has not hit, the bots go on with those he has
    Unit c; c.id = 3; attackers = { &a, &b, &c }; area = attackers;
    hits = gd::HitLog(); hits.Note(1, a.id, 1000); hits.Note(1, b.id, 1000); now = 10000; a.health = 80; b.health = 50; c.health = 10;
    auto const pick = [&] { return GuidePickTarget(&ai, &bot, &player, raidGuide); };
    selected = &c; CHECK(pick() == &b);
    selected = &a; CHECK(pick() == &a);
    weakBy[&c] = 4000; CHECK(pick() == &c);     // c stays on the healer: first
    weakBy.clear(); hits = gd::HitLog(); CHECK(pick() == nullptr);
    // a wipe: the same pack pulled again waits for his hit again
    hits.Note(1, a.id, 1000); std::uint32_t calm = 0; selected = &a; CHECK(pick() == &a);
    CHECK(gd::ForgetHits(calm, true, false, 20000)); hits.ForgetAll(1);      // dead or away
    CHECK(pick() == nullptr); CHECK(held(single));
    CHECK(!gd::ForgetHits(calm, false, true, 30000));
    CHECK(!gd::ForgetHits(calm, false, false, 31000));
    CHECK(gd::ForgetHits(calm, false, false, 36000));                          // 5 s out of combat
    // his own attack or crowd-control order goes through, by single targets only
    hits = gd::HitLog(); CHECK(held(single)); ordered = &a; CHECK(!held(single)); CHECK(!held(melee)); CHECK(!held(reach)); CHECK(pick() == &a); CHECK(held(nova));
    ordered = nullptr; selected = nullptr;
    // the Moon he set for the sheep: only the control goes through, also when he has hit the enemy before
    hits.Note(1, a.id, 1000); now = 50000; attackers = { &a }; area = { &a };
    CastCrowdControlSpellAction polymorph; polymorph.name = "polymorph"; polymorph.target = &a;
    marked = &a; sheep = &a;
    CHECK(held(single)); CHECK(held(melee)); CHECK(held(nova)); CHECK(pick() == nullptr); CHECK(!held(polymorph));
    ordered = &a; CHECK(!held(single));      // his attack order on it still goes through
    ordered = nullptr; marked = nullptr; sheep = nullptr; CHECK(!held(single));
    // healing is never held, and no guide holds nothing
    CastHealingSpellAction heal; heal.target = &a; heal.area = true; CHECK(!held(heal));
    CastHealingSpellAction flash; flash.targetName = "party member to heal"; flash.target = &bot; CHECK(!held(flash));
    guided = false; CHECK(!held(nova)); CHECK(!held(melee));

    // A chamber between the gates at x = -10 and x = 10. The bot and idle guardian are in the east room.
    guided = true; hits = gd::HitLog(); a.victim = nullptr; selected = nullptr;
    bot.healer = true;
    bot.x = 15; a.x = 14; sealedGuardian = &a;
    for (float tankX : {-15.0f, 14.0f})
    {
        player.x = tankX;
        CHECK(TortoiseBots::run::GuidePlayerOf(&bot) == &player);
        CHECK(pick() == &a); CHECK(!held(melee)); CHECK(!held(reach)); CHECK(!held(single));
    }
    marked = &a; CHECK(pick() == nullptr); CHECK(held(single)); marked = nullptr;
    attackers = { &a, &b }; area = attackers; CHECK(held(nova));
    sealedGuardian = nullptr; // the gate opens and the normal first-hit rule returns
    CHECK(pick() == nullptr); CHECK(held(melee)); CHECK(held(single));

    bot.healer = false; bot.x = 0; a.x = 0;
    guided = true; raidGuide = true; PlayerbotAI::tank = true;
    Player healer; healer.healer = true;
    a.victim = &player; b.victim = &bot; c.victim = &healer;
    attackers = { &a, &b, &c }; area = attackers; selected = &a;
    nearestReads = 0; PlayerbotAI::melee = true;
    CHECK(held(single)); CHECK(held(nova)); CHECK(pick() == &c);
    c.victim = nullptr;
    CHECK(pick() == &b);
    single.target = &b; CHECK(!held(single));
    for (unsigned i = 0; i < 40; ++i)
        CHECK(pick() == &b);
    CHECK(nearestReads == 0);
    SpellInfo const taunt{ true, false, false }, shout{ false, true, true }, damage{};
    player.incoming = { &a };
    CHECK(GuideRaidTauntHeld(&bot, &player, &taunt, &a, nullptr));
    CHECK(!GuideRaidTauntHeld(&bot, &player, &taunt, &b, nullptr));
    CHECK(!GuideRaidTauntHeld(&bot, &player, &damage, &a, nullptr));
    CHECK(GuideRaidTauntHeld(&bot, &player, &shout, &bot, nullptr));
    a.x = 20.0f;
    CHECK(!GuideRaidTauntHeld(&bot, &player, &shout, &bot, nullptr));
    // another real player who tanks keeps his enemy from a bot tank, also with little health; his order still goes through
    Player second; second.tanks = true; second.health = 20;
    Unit d, e; d.id = 4; e.id = 5; d.victim = &second;
    single.target = &d; attackers = { &d }; area = attackers; selected = nullptr;
    CHECK(held(single)); CHECK(held(nova)); CHECK(pick() == nullptr);
    ordered = &d; CHECK(!held(single)); ordered = nullptr;
    second.isBot = true; CHECK(!held(single)); CHECK(!held(nova)); CHECK(pick() == &d);     // two bot tanks still swap
    // a damage dealer goes on as before: the enemy on the weak player tank comes first
    second.isBot = false; PlayerbotAI::tank = false;
    hits.Note(1, d.id, 1000); hits.Note(1, e.id, 1000); attackers = { &e, &d }; area = attackers; selected = &e;
    CHECK(!held(single)); CHECK(pick() == &d);
    // An untouched add stays on a healer while the player tanks and any off tanks are dead.
    hits = gd::HitLog(); single.target = &c; attackers = { &c }; area = attackers;
    for (int size : {5, 40})
    {
        raidGuide = size == 40;
        int const tanks = raidGuide ? 4 : 1, healers = raidGuide ? 10 : 1;
        std::vector<Player> members(size - 1);
        group.members = {{&player}};
        for (int i = 0; i < size - 1; ++i)
        {
            Player& member = members[i];
            member.isBot = true;
            member.tanks = i < tanks - 1;
            member.alive = !member.tanks;
            member.healer = i >= tanks - 1 && i < tanks - 1 + healers;
            member.x = static_cast<float>(i + 1);
            group.members.push_back({&member});
        }
        c.victim = &members[tanks - 1];
        Player* const first = &members[tanks - 1 + healers];
        Player* const second = first + 1;
        weakBy[&c] = 2999;
        CHECK(GuideHoldsUnit(&ai, first, &player, &c, false, raidGuide));
        weakBy[&c] = 3001;
        CHECK(!GuideHoldsUnit(&ai, first, &player, &c, false, raidGuide));
        CHECK(GuideHoldsUnit(&ai, second, &player, &c, false, raidGuide));
        CHECK(GuideHoldsUnit(&ai, first, &player, &c, true, raidGuide));
        CHECK(GuidePickTarget(&ai, first, &player, raidGuide) == &c);
        CHECK(GuidePickTarget(&ai, second, &player, raidGuide) == nullptr);
        if (raidGuide)
        {
            second->x = first->x;
            CHECK(!GuideHoldsUnit(&ai, first, &player, &c, false, true));
            CHECK(GuideHoldsUnit(&ai, second, &player, &c, false, true));
        }
        group.members.clear();
    }
    if (fails) std::printf("%d failures\n", fails);
    return fails ? 1 : 0;
}
'''
        with tempfile.TemporaryDirectory() as tmp:
            source, binary = Path(tmp) / 'hold.cpp', Path(tmp) / 'hold'
            source.write_text(code)
            built = subprocess.run(['g++', '-std=c++17', '-I', str(ROOT / 'forever/src'), str(source), '-o', str(binary)],
                                   capture_output=True, text=True)
            self.assertEqual(built.returncode, 0, built.stdout + built.stderr)
            ran = subprocess.run([str(binary)], capture_output=True, text=True)
            self.assertEqual(ran.returncode, 0, ran.stdout + ran.stderr)


if __name__ == '__main__':
    unittest.main()
