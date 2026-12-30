"""Run the production dungeon healer decisions with fake combat state."""
import os
import sys
import pathlib
import shutil
import subprocess
import tempfile
import unittest

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from test_healer_wand_sleep_wiring import CLASS_STRATEGY, PRIEST_TRIG, ROOT, TRIGGERS, body


FAKES = r"""
#include "ai/playerbot/HealerManaPolicy.h"
#include "ai/playerbot/WandPolicy.h"

#include <algorithm>
#include <array>
#include <cassert>
#include <list>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

using namespace ai;
using uint8 = std::uint8_t;
constexpr int POWER_MANA = 0, DIFFICULTY_NONE = 0, STRATEGY_TYPE_HEAL = 16;
constexpr int SPELL_EFFECT_SCHOOL_DAMAGE = 1, SPELL_EFFECT_APPLY_AURA = 2, SPELL_AURA_PERIODIC_DAMAGE = 3;
constexpr unsigned MAX_EFFECT_INDEX = 1;

struct Map
{
    bool dungeon = true, raid = false;
    bool IsDungeon() const { return dungeon; }
    bool IsRaid() const { return raid; }
};
struct Unit;
struct ObjectGuid
{
    Unit const* unit;
    bool IsEmpty() const { return !unit; }
    bool operator==(ObjectGuid other) const { return unit == other.unit; }
};
struct Unit
{
    Map* map = nullptr;
    Unit* victim = nullptr;
    std::vector<Unit*> attackers;
    bool alive = true, friendly = false;
    Map* FindMap() const { return map; }
    bool IsInWorld() const { return true; }
    bool IsAlive() const { return alive; }
    Unit* GetVictim() const { return victim; }
    auto const& getAttackers() const { return attackers; }
    unsigned GetHealth() const { return 100; }
    unsigned GetMapId() const { return 1; }
    ObjectGuid GetGUID() const { return {this}; }
};
struct Player;
struct Group
{
    std::vector<Player*> members;
    bool raid = false;
    bool isRaidGroup() const { return raid; }
};
struct Player : Unit
{
    Group* group = nullptr;
    Unit* pet = nullptr;
    uint8 classId = 5;
    bool battleground = false;
    bool wand = false;
    bool realPlayer = false;
    Group* GetGroup() const { return group; }
    Unit* GetPet() const { return pet; }
    uint8 GetClass() const { return classId; }
    bool InBattleground() const { return battleground; }
    unsigned GetMaxPower(int) const { return 100; }
};
enum class BotState { BOT_STATE_COMBAT };
struct Engine
{
    bool healer = true;
    bool ContainsStrategy(int) const { return healer; }
};
struct PlayerbotAI
{
    Player* bot;
    Unit* current = nullptr;
    Unit* ordered = nullptr;
    Unit* novaTarget = nullptr;
    bool nonCombatHealer = false, realPlayer = false;
    Engine combat;
    uint8 health = 100, mana = 100;
    Player* GetBot() const { return bot; }
    Engine* GetEngineByState(BotState) { return &combat; }
    bool ContainsStrategy(int) const { return nonCombatHealer || combat.healer; }
    bool IsRealPlayer() const { return realPlayer; }
    bool IsRealPlayer(Player* member) const { return member->realPlayer; }
    bool HasPullWindow() const { return false; }
    bool RunHealOnly() const { return false; }

    template<class T> T Value(std::string_view name) const
    {
        if constexpr (std::is_same_v<T, Unit*>)
            return current;
        else if constexpr (std::is_same_v<T, ObjectGuid>)
            return {ordered};
        else if constexpr (std::is_same_v<T, bool>)
            return true;
        else if (name == "health")
            return health;
        else
            return mana;
    }
};
#define AI_VALUE(type, name) (ai->Value<type>(name))
#define AI_VALUE2(type, name, qualifier) AI_VALUE(type, name)

auto const& LiveGroupMembers(Group* group) { return group->members; }
bool NoGroupMemberNear(Player*) { return false; }
bool SideRoomCutOff(PlayerbotAI*, Player*) { return false; }
bool StandPullPlayerOrdered(PlayerbotAI* ai, Unit* target) { return target && target == ai->ordered; }
bool RaidHealerShouldHoldDamage(PlayerbotAI*) { return false; }
bool TargetFightsGroup(Player*, Unit* target) { return target && target->GetVictim(); }
Unit* PriestHolyNovaTarget(PlayerbotAI* ai, bool, float&) { return ai->novaTarget; }
bool HasWandEquipped(Player* bot) { return bot->wand; }
bool WandCanShootTarget(PlayerbotAI*, Player*, Unit*) { return true; }
unsigned WandAverageDamage(Player*) { return 10; }

struct
{
    bool IsFriendlyTo(Player* bot, Unit* target) const { return target == bot || target->friendly; }
} sServerFacade;
struct
{
    uint8 lowMana = 15, healerWandManaPct = 15, almostFullHealth = 90;
} sPlayerbotAIConfig;

struct SpellEffectInfo { int Effect = SPELL_EFFECT_SCHOOL_DAMAGE, ApplyAuraName = 0; };
struct SpellInfo
{
    unsigned cost;
    std::array<SpellEffectInfo, 1> effects{};
    auto const& GetEffects() const { return effects; }
};
struct SpellMgr
{
    SpellInfo paid{1}, free{0};
    SpellInfo const* GetSpellInfo(unsigned id, int) const { return id == 1 ? &paid : &free; }
} spellMgr;
auto* sSpellMgr = &spellMgr;
namespace TbSpellHelpers
{
    int PowerType(SpellInfo const*) { return POWER_MANA; }
    unsigned PowerCost(SpellInfo const* info, Player*) { return info->cost; }
}

struct Action
{
    virtual ~Action() = default;
    Unit* target = nullptr;
    virtual Unit* GetTarget() { return target; }
};
struct CastSpellAction : Action
{
    CastSpellAction(std::string const& name, Unit* target, unsigned id = 1) : name(name), id(id)
    {
        this->target = target;
    }
    std::string name;
    unsigned id;
    std::string const& GetSpellName() const { return name; }
    unsigned GetSpellID() const { return id; }
};
struct CastHealingSpellAction : CastSpellAction { using CastSpellAction::CastSpellAction; };
struct CastShootAction : CastSpellAction { using CastSpellAction::CastSpellAction; };
struct Multiplier
{
    PlayerbotAI* ai;
    explicit Multiplier(PlayerbotAI* ai) : ai(ai) {}
    virtual ~Multiplier() = default;
    virtual float GetValue(Action*) = 0;
};
struct WandManaMultiplier : Multiplier
{
    using Multiplier::Multiplier;
    float GetValue(Action*) override;
};
struct ClassStrategy
{
    PlayerbotAI* ai;
    void InitCombatMultipliers(std::list<Multiplier*>&);
};
struct HealerShouldAttackTrigger
{
    PlayerbotAI* ai;
    Player* bot;
    bool checkMana;
    bool IsActive();
};
struct PriestHolyNovaTrigger : HealerShouldAttackTrigger
{
    explicit PriestHolyNovaTrigger(PlayerbotAI* ai) : HealerShouldAttackTrigger{ai, ai->GetBot(), true} {}
    bool IsActive();
};
namespace ai
{
    bool IsGroupedHealer(PlayerbotAI*);
    bool HealerHoldsDungeonDamage(PlayerbotAI*, Unit*);
}
"""

CASES = r"""
int main()
{
    Map map, otherInstance;
    Player bot, tank, player;
    Unit pet, guardian;
    Group group{{&bot, &tank}};
    bot.group = &group;
    bot.map = tank.map = pet.map = guardian.map = &map;
    tank.pet = &pet;
    tank.friendly = true;
    player.realPlayer = true;
    bot.wand = true;
    Unit enemies[6];
    for (int i = 0; i < 4; ++i)
    {
        enemies[i].victim = &tank;
        tank.attackers.push_back(&enemies[i]);
    }
    enemies[4].victim = &pet;
    tank.attackers.push_back(&enemies[4]); // Stale entry on a previous victim.
    enemies[5].victim = &guardian;
    guardian.attackers.push_back(&enemies[5]);

    PlayerbotAI ai{&bot, &enemies[0], nullptr, &enemies[1]};
    std::list<Multiplier*> multipliers;
    ClassStrategy{&ai}.InitCombatMultipliers(multipliers);
    assert(multipliers.size() == 1);
    std::unique_ptr<Multiplier> multiplier(multipliers.front());
    Multiplier& mana = *multiplier;
    PriestHolyNovaTrigger novaTrigger(&ai);
    HealerShouldAttackTrigger wandTrigger{&ai, &bot, false};
    CastSpellAction smite("smite", ai.current), nova("holy nova", ai.novaTarget);
    pet.attackers.push_back(&enemies[4]);
    assert(!HealerHoldsDungeonDamage(&ai, ai.current));
    assert(mana.GetValue(&smite) == 1.0f);

    group.members.push_back(&player);
    player.map = &otherInstance;
    assert(player.GetMapId() == bot.GetMapId());
    assert(!HealerHoldsDungeonDamage(&ai, ai.current));
    assert(mana.GetValue(&smite) == 1.0f);

    player.map = &map;
    pet.attackers.clear();
    assert(!HealerHoldsDungeonDamage(&ai, ai.current));
    assert(mana.GetValue(&smite) == 1.0f);

    pet.attackers.push_back(&enemies[4]);
    assert(HealerHoldsDungeonDamage(&ai, ai.current));
    for (auto name : {"shadow word: pain", "holy fire", "smite", "mind blast", "starshards", "moonfire", "wrath",
            "starfire", "lightning bolt", "chain lightning", "flame shock", "hammer of wrath", "holy shock",
            "holy strike", "exorcism", "consecration"})
    {
        CastSpellAction paid(name, ai.current);
        CastSpellAction free(name, ai.current, 2);
        assert(mana.GetValue(&paid) == 0.0f);
        assert(mana.GetValue(&free) == 1.0f);
    }
    for (auto name : {"earth shock", "holy nova", "dispel magic", "power infusion"})
    {
        CastSpellAction action(name, ai.novaTarget);
        assert(mana.GetValue(&action) == 1.0f);
    }
    Action bossInterrupt;
    CastHealingSpellAction healingShock("holy shock", &tank);
    CastShootAction shoot("shoot", ai.current);
    assert(mana.GetValue(&bossInterrupt) == 1.0f);
    assert(mana.GetValue(&healingShock) == 1.0f);
    assert(mana.GetValue(&shoot) == 1.0f && wandTrigger.IsActive());
    assert(novaTrigger.IsActive() && mana.GetValue(&nova) == 1.0f);
    ai.health = 89;
    assert(!novaTrigger.IsActive());
    ai.health = 100;

    bot.classId = 2;
    bot.wand = false;
    CastSpellAction friendlyShock("holy shock", &tank), selfShock("holy shock", &bot);
    CastSpellAction enemyShock("holy shock", ai.current), judgement("judgement", ai.current);
    CastSpellAction consecration("consecration", &bot);
    assert(mana.GetValue(&friendlyShock) == 1.0f);
    assert(mana.GetValue(&selfShock) == 1.0f);
    assert(mana.GetValue(&enemyShock) == 0.0f);
    assert(mana.GetValue(&judgement) == 1.0f);
    assert(mana.GetValue(&consecration) == 0.0f);
    ai.nonCombatHealer = true;
    ai.combat.healer = false;
    assert(!HealerHoldsDungeonDamage(&ai, ai.current));
    assert(mana.GetValue(&consecration) == 1.0f);
    ai.nonCombatHealer = false;
    ai.combat.healer = true;
    ai.ordered = ai.current;
    assert(mana.GetValue(&consecration) == 1.0f);
    ai.ordered = nullptr;
    bot.classId = 5;
    bot.wand = true;

    ai.ordered = ai.current;
    assert(mana.GetValue(&smite) == 1.0f);
    assert(novaTrigger.IsActive() && mana.GetValue(&nova) == 1.0f);
    CastSpellAction otherSmite("smite", ai.novaTarget);
    assert(mana.GetValue(&otherSmite) == 0.0f);
    ai.ordered = nullptr;

    bot.classId = 7;
    bot.wand = false;
    CastSpellAction lightning("lightning bolt", ai.current);
    assert(mana.GetValue(&lightning) == 0.0f);
    ai.combat.healer = false;
    assert(mana.GetValue(&lightning) == 1.0f);
    ai.combat.healer = true;
    for (bool* outsideScope : {&map.raid, &group.raid, &bot.battleground, &ai.realPlayer})
    {
        *outsideScope = true;
        assert(mana.GetValue(&lightning) == 1.0f);
        *outsideScope = false;
    }
    bot.group = nullptr;
    assert(mana.GetValue(&lightning) == 1.0f);
    bot.group = &group;
    enemies[4].alive = false;
    assert(mana.GetValue(&lightning) == 1.0f);
}
"""


class HealerDungeonDamageRuntimeTest(unittest.TestCase):

    def test_real_group_member_must_be_in_the_healers_instance(self):
        hold = body(TRIGGERS, "bool ai::HealerHoldsDungeonDamage(")
        self.assertRegex(hold, r"if \(member->IsInWorld\(\) && member->FindMap\(\) == map && ai->IsRealPlayer\(member\)\)")
    @unittest.skipUnless(shutil.which("g++"), "g++ unavailable")
    def test_large_pull_cast_decisions(self):
        definitions = (
            (TRIGGERS, "bool ai::IsGroupedHealer("),
            (TRIGGERS, "bool ai::HealerHoldsDungeonDamage("),
            (TRIGGERS, "bool HealerShouldAttackTrigger::IsActive()"),
            (PRIEST_TRIG, "bool PriestHolyNovaTrigger::IsActive()"),
            (CLASS_STRATEGY, "bool HealerOffdpsSpell("),
            (CLASS_STRATEGY, "bool SpellCostsMana("),
            (CLASS_STRATEGY, "bool ManaDamageSpell("),
            (CLASS_STRATEGY, "float WandManaMultiplier::GetValue("),
            (CLASS_STRATEGY, "void ClassStrategy::InitCombatMultipliers("),
        )
        source = FAKES + "\n".join(body(text, signature) + "\n}\n" for text, signature in definitions) + CASES
        with tempfile.TemporaryDirectory(prefix="healer-dungeon-damage-") as directory:
            cpp = pathlib.Path(directory) / "test.cpp"
            executable = cpp.with_suffix("")
            cpp.write_text(source)
            subprocess.run(["g++", "-std=c++17", "-I", str(ROOT), str(cpp), "-o", str(executable)], check=True, timeout=60)
            subprocess.run([str(executable)], cwd=directory, check=True, timeout=60)


if __name__ == "__main__":
    unittest.main()
