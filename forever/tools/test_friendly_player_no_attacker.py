"""A party healer walking to a bot holds it as her victim, because the core only runs a chase while the chaser's
victim is its target. Self-defence in AttackersValue::IsValid skips the friendly check, so the player branch asks
again: without that the healer stayed an "attacker" of the tank and the tank never left the combat state."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[2]
ATTACKERS = ROOT / "ai/playerbot/strategy/values/AttackersValue.cpp"
MACROS = ROOT / "ai/playerbot/strategy/ValueMacros.h"
MOVEMENT = ROOT / "ai/playerbot/strategy/actions/MovementActions.cpp"
FRIENDLY_CHECK = "if (sServerFacade.IsFriendlyTo(playerToCheckAgainst, target))"
# The three cases that only the check in the player branch can refuse: inside the distance limit of 63 yd.
RED_WITHOUT_CHECK = ["healer at 60.5 yd", "healer at 60.8 yd", "healer at 62.1 yd"]

# The shipped IsValid, duel helper and value macro, over stand-ins that hold what they read. `friendly` stands for
# the core's reaction between the bot and the unit; a charm or an enemy team makes it false.
HARNESS = r"""
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <list>
#include <string>
using uint32 = std::uint32_t;

struct ObjectGuid
{
    uint32 low = 0;
    bool pet = false;
    bool operator==(ObjectGuid const& other) const { return low == other.low; }
    bool IsPet() const { return pet; }
    static ObjectGuid const Empty;
};
ObjectGuid const ObjectGuid::Empty{};

struct Unit
{
    virtual ~Unit() = default;
    ObjectGuid guid;
    float x = 0.0f;
    bool friendly = false;
    bool inCombat = true;
    bool escortAttacker = false;
    Unit* victim = nullptr;
    std::list<Unit*> attackers;
    ObjectGuid GetGUID() const { return guid; }
    Unit* GetVictim() const { return victim; }
    bool IsInCombat() const { return true; }
    std::list<Unit*> const& getAttackers() const { return attackers; }
    // Each side adds 1.5 yd of combat reach.
    bool IsWithinDist(Unit const* other, float range, bool) const { return std::fabs(x - other->x) <= range + 3.0f; }
};

struct PlayerbotAI;
struct Player;
struct DuelInfo { Player* Opponent = nullptr; };
struct Player : Unit
{
    PlayerbotAI* ai = nullptr;
    DuelInfo* duel = nullptr;
    std::string GetName() const { return "player"; }
};
struct Creature : Unit
{
    bool evade = false;
    bool IsInEvadeMode() const { return evade; }
};

enum class BotState { BOT_STATE_COMBAT };
template <class T> struct Value { T value{}; T Get() { return value; } };
struct AiObjectContext
{
    template <class T> Value<T>* GetValue(char const*) { static Value<T> value; return &value; }
};
// A bot led by a real player.
struct PlayerbotAI
{
    AiObjectContext context;
    AiObjectContext* GetAiObjectContext() { return &context; }
    bool WalkIgnoresUnattackable(Unit*) { return false; }
    bool WasRecentlyDamagedBy(Unit*) { return false; }
    bool HasStrategy(char const*, BotState) { return true; }
    bool HasRealPlayerMaster() { return true; }
    bool HasActivePlayerMaster() { return true; }
    bool ShouldAvoidPlayerKiller(std::string const&) { return false; }
};
struct PlayerbotAIStorage
{
    static PlayerbotAIStorage& Instance() { static PlayerbotAIStorage storage; return storage; }
    PlayerbotAI* GetAI(Player* player) { return player ? player->ai : nullptr; }
};
struct WorldPvpSeekChecks { static bool IsSeeking(PlayerbotAI*, Player*) { return false; } };
struct EnemyPlayerValue { static float GetMaxAttackDistance(Player*) { return 60.0f; } };
struct PossibleTargetsValue
{
    // As the real one: a friendly unit is no possible target.
    static bool IsValid(Unit* target, Player*) { return target && !target->friendly; }
};
struct { bool IsInPvpProhibitedZone(uint32) const { return false; } } sPlayerbotAIConfig;
struct
{
    uint32 GetAreaId(Unit*) const { return 0; }
    bool IsFriendlyTo(Unit*, Unit* to) const { return to->friendly; }
} sServerFacade;

struct AttackersValue
{
    static bool IsValid(Unit* target, Player* player, Player* owner = nullptr, bool checkInCombat = true,
        bool validatePossibleTarget = true, bool ignoreFriendlyQuestGiver = false);
    static bool FriendlyQuestGiverBlocked(Unit*, Player*) { return false; }
    static bool CharmedAllyOffLimits(Unit*, Player*) { return false; }
    static bool CharmedAllyDamageBreakOpen(Unit*, Player*) { return false; }
    static bool InCombat(Unit* target, Player*, bool) { return target->inCombat; }
    static bool IgnoreTarget(Unit*, Player*) { return false; }
};

static bool SideRoomPlayerGuardian(PlayerbotAI*, Player*, Unit*) { return false; }
static bool AttacksPartyEscort(Unit* target, Player*) { return target->escortAttacker; }

@MACRO@
@DUEL@
@ISVALID@

int failures = 0;
void Expect(char const* name, bool got, bool want)
{
    if (got != want)
    {
        std::printf("%s\n", name);
        ++failures;
    }
}

int main()
{
    PlayerbotAI tankAi, otherAi, healerAi;
    Player tank, other, healer;
    tank.guid.low = 1;
    tank.ai = &tankAi;
    other.guid.low = 2;
    other.ai = &otherAi;
    healer.guid.low = 3;
    healer.ai = &healerAi;
    healer.friendly = true;
    healer.victim = &tank;

    struct { char const* name; float yards; } const walking[] = {
        {"healer at 60.5 yd", 60.5f}, {"healer at 60.8 yd", 60.8f}, {"healer at 62.1 yd", 62.1f},
        {"healer at 63.4 yd", 63.4f}, {"healer at 67.6 yd", 67.6f}};
    for (auto const& step : walking)
    {
        healer.x = step.yards;
        Expect(step.name, AttackersValue::IsValid(&healer, &tank, &tank), false);
    }
    healer.x = 30.0f;
    Expect("healer seen by another member", AttackersValue::IsValid(&healer, &tank, &other), false);

    // An enemy player: the other faction, or a battleground opponent.
    Player enemy;
    enemy.guid.low = 4;
    enemy.x = 30.0f;
    enemy.victim = &tank;
    Expect("hostile player on the bot", AttackersValue::IsValid(&enemy, &tank, &tank), true);

    // In the duel countdown the opponent is still friendly.
    Player opponent;
    opponent.guid.low = 5;
    opponent.x = 30.0f;
    opponent.friendly = true;
    opponent.victim = &tank;
    DuelInfo duel;
    duel.Opponent = &opponent;
    tank.duel = &duel;
    Expect("duel opponent in the countdown", AttackersValue::IsValid(&opponent, &tank, &tank), true);
    tank.duel = nullptr;

    // A party member a creature has charmed: the core calls her hostile.
    healer.friendly = false;
    healer.x = 10.0f;
    Expect("charmed party member", AttackersValue::IsValid(&healer, &tank, &tank), true);

    Creature mob;
    mob.guid.low = 6;
    mob.victim = &tank;
    mob.x = 80.0f;
    Expect("creature running away", AttackersValue::IsValid(&mob, &tank, &tank), true);
    // Stunned or feared, the bot has no victim of its own; the rule asks only for the creature's.
    mob.x = 5.0f;
    Expect("creature on a stunned or feared bot", AttackersValue::IsValid(&mob, &tank, &tank), true);
    mob.evade = true;
    Expect("evading creature still on the bot", AttackersValue::IsValid(&mob, &tank, &tank), true);
    mob.evade = false;
    mob.guid.pet = true;
    Expect("enemy pet on the bot", AttackersValue::IsValid(&mob, &tank, &tank), true);
    mob.guid.pet = false;
    mob.friendly = true;
    Expect("friendly creature on the bot", AttackersValue::IsValid(&mob, &tank, &tank), false);
    // A creature attacking the party's escort is a valid target even when it does not fight the bot.
    mob.friendly = false;
    mob.victim = nullptr;
    mob.inCombat = false;
    Expect("creature out of combat", AttackersValue::IsValid(&mob, &tank, &tank), false);
    mob.escortAttacker = true;
    Expect("escort attacker", AttackersValue::IsValid(&mob, &tank, &tank), true);
    return failures ? 1 : 0;
}
"""


def read(path):
    return path.read_text().replace("\r\n", "\n")


def function(source, head):
    """The shipped function that starts with `head`, up to its closing brace in the first column."""
    start = source.index(head)
    return source[start:source.index("\n}\n", start) + len("\n}\n")]


def is_valid():
    return function(read(ATTACKERS), "bool AttackersValue::IsValid(")


def failed_cases(shipped):
    macro = next(line for line in read(MACROS).split("\n") if line.startswith("#define PAI_VALUE("))
    duel = function(read(ATTACKERS), "static ObjectGuid DuelOpponentGuid(")
    code = HARNESS.replace("@MACRO@", macro).replace("@DUEL@", duel).replace("@ISVALID@", shipped)
    with tempfile.TemporaryDirectory() as tmp:
        exe = str(Path(tmp) / "rule")
        subprocess.run(["g++", "-std=c++17", "-x", "c++", "-", "-o", exe], text=True, check=True, input=code)
        result = subprocess.run([exe], capture_output=True, text=True)
    cases = result.stdout.splitlines()
    if result.returncode != (1 if cases else 0):
        raise AssertionError(f"the harness ended with {result.returncode}: {result.stderr}")
    return cases


class FriendlyPlayerNoAttacker(unittest.TestCase):
    def test_who_is_an_attacker(self):
        self.assertEqual(failed_cases(is_valid()), [])

    def test_the_healer_cases_need_the_friendly_check(self):
        pattern = r"[ \t]*" + re.escape(FRIENDLY_CHECK) + r"\n[ \t]*return false;\n"
        without, removed = re.subn(pattern, "", is_valid())
        self.assertEqual(removed, 1)
        self.assertEqual(failed_cases(without), RED_WITHOUT_CHECK)

    def test_the_check_stands_beside_the_distance_check(self):
        body = is_valid()
        branch = body[body.index("if (enemyPlayer && !damageBreakAlly)"):body.index("else if (!enemyPlayer)")]
        start = branch.index("if (!isDuelOpponent)")
        block = branch[start:branch.index("\n        }\n", start)]
        self.assertIn(FRIENDLY_CHECK, block)
        self.assertLess(block.index(FRIENDLY_CHECK), block.index("GetMaxAttackDistance"))

    def test_the_chase_still_takes_the_patient_as_its_target(self):
        movement = read(MOVEMENT)
        magma = function(movement, "bool MovementAction::HoldMeleeChaseOutOfMagma(")
        self.assertRegex(magma, r"bot->SetSelection\(chased->GetGUID\(\)\);\s*"
                         r"bot->Attack\(chased, false\);\s*return GuardedChase\(chased,")
        chase = function(movement, "bool MovementAction::ChaseNearTarget(Unit* chased,")
        self.assertIn("WorldObject* const obj = chased;", chase)
        self.assertRegex(chase, r"if \(!ai->IsOrderedRogueTarget\(chased\) \|\| bot->GetVictim\(\) != chased \|\|\s*"
                         r"!bot->HasUnitState\(UNIT_STATE_MELEE_ATTACKING\)\)\s*bot->Attack\(chased, false\);")
        self.assertRegex(chase, r"sServerFacade.GetChaseTarget\(bot\) != obj\)\s*return false;\s*keepChaseVictim\(\);")
        self.assertEqual(chase.count("keepChaseVictim();"), 2)
        self.assertLess(chase.rindex("keepChaseVictim();"), chase.index("if (!GuardedChase(chased,"))


if __name__ == "__main__":
    unittest.main()
