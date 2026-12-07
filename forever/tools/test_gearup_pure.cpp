// Standalone test of the PURE half of `.tb gearup` (forever/src/host/cmd/TbGearupPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_gearup_pure.cpp -o /tmp/test_gearup_pure && /tmp/test_gearup_pure
//
// It pins the four choices the command makes without a server: the role stat weights, the class/level proficiency gate, the blue-before-
// green quality order and the item-id tie-break, and the level cap (stored and derived required level).
#include "ai/playerbot/policy/world/PoolRegistryPolicy.h"
#include "forever/src/host/cmd/TbGearupPure.h"

#include <cstdio>
#include <string>
#include <vector>

namespace g = TortoiseBots::gearup;
namespace w = TortoiseBots::world;

namespace
{
int g_checks = 0;
int g_fail = 0;

#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

// The core's values, kept local so this test stays a one-header build.
constexpr uint8_t kArmor = 4;
constexpr uint8_t kCloth = 1, kLeather = 2, kMail = 3, kPlate = 4, kShield = 6;
constexpr uint8_t kChest = 5, kMainHand = 15, kOffhand = 16;
constexpr uint8_t kInvShield = 14, kInvHoldable = 23, kInvOneHand = 13, kInvTwoHand = 17;
constexpr uint8_t kWeapon = 2, kSword = 7;

g::Candidate Make(uint32_t id, uint8_t quality, uint16_t ilvl, uint8_t required, uint8_t invType,
                  uint8_t itemClass, uint8_t subClass, int32_t score = 0)
{
    g::Candidate c;
    c.itemId = id;
    c.quality = quality;
    c.itemLevel = ilvl;
    c.requiredLevel = required;
    c.inventoryType = invType;
    c.itemClass = itemClass;
    c.subClass = subClass;
    c.score = score;
    return c;
}

g::Context Slot(uint8_t playerClass, g::Role role, uint32_t level, uint8_t slot, bool dual = false, bool twoHand = false)
{
    g::Context c;
    c.playerClass = playerClass;
    c.role = role;
    c.level = level;
    c.slot = slot;
    c.canDualWield = dual;
    c.mainHandIsTwoHanded = twoHand;
    return c;
}

void TestRoleWeights()
{
    g::ItemFacts stamina;
    stamina.Add(g::StatStamina, 20);
    g::ItemFacts intellect;
    intellect.Add(g::StatIntellect, 20);
    g::ItemFacts spirit;
    spirit.Add(g::StatSpirit, 20);
    g::ItemFacts strength;
    strength.Add(g::StatStrength, 20);
    g::ItemFacts spellPower;
    spellPower.Add(g::StatSpellPower, 20);
    g::ItemFacts defence;
    defence.Add(g::StatDefense, 20);

    // Tank: stamina and defence beat a damage stat.
    CHECK(g::ScoreItem(stamina, g::Role::Tank) > g::ScoreItem(strength, g::Role::Tank));
    CHECK(g::ScoreItem(defence, g::Role::Tank) > g::ScoreItem(strength, g::Role::Tank));
    // Healer: intellect and spirit, not strength.
    CHECK(g::ScoreItem(intellect, g::Role::Healer) > g::ScoreItem(stamina, g::Role::Healer));
    CHECK(g::ScoreItem(spirit, g::Role::Healer) > 0);
    CHECK(g::ScoreItem(strength, g::Role::Healer) == 0);
    // Melee: strength beats intellect.
    CHECK(g::ScoreItem(strength, g::Role::Melee) > g::ScoreItem(intellect, g::Role::Melee));
    // Caster: spell power beats strength.
    CHECK(g::ScoreItem(spellPower, g::Role::Caster) > g::ScoreItem(strength, g::Role::Caster));

    // Armour is the tank's own weight and nothing for the others.
    g::ItemFacts armour;
    armour.armour = 300;
    CHECK(g::ScoreItem(armour, g::Role::Tank) > 0);
    CHECK(g::ScoreItem(armour, g::Role::Caster) == 0);
}

void TestQualityAndDeterminism()
{
    // A blue beats a green even when the green carries the heavier stat line.
    {
        std::vector<g::Candidate> pool = {
            Make(1200, g::kQualityRare, 60, 55, kChest, kArmor, kPlate, 50),
            Make(1100, g::kQualityUncommon, 60, 55, kChest, kArmor, kPlate, 99),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 60, 4)) == 1200);
    }
    // Two equal blues: the lower id wins, whatever the pool order.
    {
        std::vector<g::Candidate> pool = {
            Make(1300, g::kQualityRare, 60, 55, kChest, kArmor, kPlate, 30),
            Make(1250, g::kQualityRare, 60, 55, kChest, kArmor, kPlate, 30),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 60, 4)) == 1250);
        std::swap(pool[0], pool[1]);
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 60, 4)) == 1250);
    }
    // A white or epic piece is not drawn at all, even if it scores highest.
    {
        std::vector<g::Candidate> pool = {
            Make(1400, 1, 60, 55, kChest, kArmor, kPlate, 999),
            Make(1401, 4, 60, 55, kChest, kArmor, kPlate, 999),
            Make(1402, g::kQualityUncommon, 60, 55, kChest, kArmor, kPlate, 1),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 60, 4)) == 1402);
    }
}

void TestWeaponChoice()
{
    // A level-38 melee: two stat-less equal-quality weapons score alike, so the higher item level wins and never the lower id.
    {
        std::vector<g::Candidate> pool = {
            Make(1001, g::kQualityRare, 26, 30, kInvOneHand, kWeapon, kSword),
            Make(1002, g::kQualityRare, 40, 38, kInvOneHand, kWeapon, kSword),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 38, kMainHand)) == 1002);
        std::swap(pool[0], pool[1]);
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 38, kMainHand)) == 1002);
    }
    // A stat-less weapon still carries its damage: the higher DPS scores higher for every role that wields one.
    {
        g::ItemFacts slow;
        slow.weaponDps = 20;
        g::ItemFacts fast;
        fast.weaponDps = 28;
        CHECK(g::ScoreItem(fast, g::Role::Melee) > g::ScoreItem(slow, g::Role::Melee));
        CHECK(g::ScoreItem(fast, g::Role::Tank) > g::ScoreItem(slow, g::Role::Tank));
        CHECK(g::ScoreItem(fast, g::Role::Caster) > g::ScoreItem(slow, g::Role::Caster));
    }
    // A weapon's DPS does not drown the stat line of a heavier piece.
    {
        g::ItemFacts statted;
        statted.weaponDps = 18;
        statted.Add(g::StatStrength, 12);
        g::ItemFacts bare;
        bare.weaponDps = 22;
        CHECK(g::ScoreItem(statted, g::Role::Melee) > g::ScoreItem(bare, g::Role::Melee));
    }
    // Equal quality, score and item level: the lower id still breaks the tie.
    {
        std::vector<g::Candidate> pool = {
            Make(1102, g::kQualityRare, 40, 38, kInvOneHand, kWeapon, kSword),
            Make(1101, g::kQualityRare, 40, 38, kInvOneHand, kWeapon, kSword),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 38, kMainHand)) == 1101);
    }
}

void TestOffhandRoom()
{
    // Only a two-hander onto the main hand moves the worn off hand, and only when Titan Grip cannot keep the pair.
    CHECK(g::OffhandMovesForSwap(kMainHand, kInvTwoHand, false));
    CHECK(!g::OffhandMovesForSwap(kMainHand, kInvTwoHand, true));
    CHECK(!g::OffhandMovesForSwap(kOffhand, kInvTwoHand, false));
    CHECK(!g::OffhandMovesForSwap(kMainHand, kInvOneHand, false));
    CHECK(!g::OffhandMovesForSwap(kMainHand, kInvShield, false));
}

void TestSlotReservation()
{
    std::vector<uint32_t> picked;
    g::ReserveSlot(2400, picked);
    g::ReserveSlot(2400, picked);   // a kept slot reserves its piece once
    g::ReserveSlot(0, picked);      // no piece, nothing reserved
    g::ReserveSlot(2401, picked);
    CHECK(picked.size() == 2);
    CHECK(picked[0] == 2400 && picked[1] == 2401);
}

void TestPairedSlots()
{
    CHECK(g::PairedSlot(10) == 11);   // FINGER1 <-> FINGER2
    CHECK(g::PairedSlot(11) == 10);
    CHECK(g::PairedSlot(12) == 13);   // TRINKET1 <-> TRINKET2
    CHECK(g::PairedSlot(13) == 12);
    CHECK(g::PairedSlot(15) == 255);  // not a pair

    // The piece worn in the other finger slot is not granted again, unless both slots already hold it.
    CHECK(g::DuplicatesPairedSlot(3000, 3001, 3000));
    CHECK(!g::DuplicatesPairedSlot(3000, 3000, 3000));
    CHECK(!g::DuplicatesPairedSlot(3000, 3001, 3002));
    CHECK(!g::DuplicatesPairedSlot(0, 0, 0));
}

void TestImplicitCasterPower()
{
    g::ItemFacts bare;
    g::ItemFacts healing;
    healing.spellHealing = 100;
    g::ItemFacts spellPower;
    spellPower.spellPower = 100;
    g::ItemFacts spellDamage;
    spellDamage.spellDamage = 100;

    // A weapon flagged with implicit healing, spell power or spell damage is worth its tooltip line.
    CHECK(g::ScoreItem(healing, g::Role::Healer) > g::ScoreItem(bare, g::Role::Healer));
    CHECK(g::ScoreItem(spellPower, g::Role::Healer) > g::ScoreItem(bare, g::Role::Healer));
    CHECK(g::ScoreItem(spellPower, g::Role::Caster) > g::ScoreItem(bare, g::Role::Caster));
    CHECK(g::ScoreItem(spellDamage, g::Role::Caster) > g::ScoreItem(bare, g::Role::Caster));
}

void TestImprovementBeforeQuality()
{
    // A worn piece at 80: the uncommon 90 improves it, the rare 70 does not. Rare-first alone would pick the rare and then keep
    // the worn piece, hiding the uncommon upgrade on every rerun.
    std::vector<g::Candidate> pool = {
        Make(1200, g::kQualityRare, 40, 38, kChest, kArmor, kMail, 70),
        Make(1201, g::kQualityUncommon, 40, 38, kChest, kArmor, kMail, 90),
    };
    g::Candidate worn = Make(1100, g::kQualityUncommon, 38, 36, kChest, kArmor, kMail, 80);
    g::Context ctx = Slot(1, g::Role::Melee, 38, 4);
    CHECK(g::ChooseBest(pool, ctx) == 1200);                     // an empty slot still prefers the rare
    CHECK(g::ChooseBest(pool, ctx, &worn) == 1201);              // replacing looks for an improvement first
    // Equal score, higher item level still improves the worn piece.
    g::Candidate higher = Make(1202, g::kQualityUncommon, 42, 38, kChest, kArmor, kMail, 80);
    std::vector<g::Candidate> level = { higher };
    CHECK(g::ChooseBest(level, ctx, &worn) == 1202);
    // Nothing better than the worn piece: no candidate.
    std::vector<g::Candidate> worse = { Make(1203, g::kQualityRare, 36, 30, kChest, kArmor, kMail, 79) };
    CHECK(g::ChooseBest(worse, ctx, &worn) == 0);
}

void TestTwoHandBeatsPair()
{
    // A two-hander must beat the worn main hand and the worn off hand together unless replace asks for the best set.
    CHECK(g::TwoHandBeatsPair(120, 60, 40));
    CHECK(!g::TwoHandBeatsPair(100, 60, 40));
    CHECK(!g::TwoHandBeatsPair(99, 60, 40));
    CHECK(g::TwoHandBeatsPair(61, 0, 60));
}

void TestReplacementRule()
{
    g::Candidate worn = Make(1700, g::kQualityRare, 40, 55, kChest, kArmor, kPlate, 50);
    g::Candidate same = Make(1600, g::kQualityRare, 40, 55, kChest, kArmor, kPlate, 50);
    CHECK(!g::Replaces(same, worn));   // equal piece stays even when its id is lower

    g::Candidate better = Make(1601, g::kQualityRare, 40, 55, kChest, kArmor, kPlate, 51);
    CHECK(g::Replaces(better, worn));

    // Quality alone no longer decides: the worn high-level green keeps its slot against a low-level blue with the same score.
    g::Candidate wornGreen = Make(1602, g::kQualityUncommon, 45, 55, kChest, kArmor, kPlate, 60);
    g::Candidate blueLow = Make(1603, g::kQualityRare, 30, 25, kChest, kArmor, kPlate, 60);
    CHECK(!g::Replaces(blueLow, wornGreen));
    // Same score, higher item level: replaced, whatever the quality.
    g::Candidate greenHigh = Make(1604, g::kQualityUncommon, 50, 55, kChest, kArmor, kPlate, 50);
    CHECK(g::Replaces(greenHigh, worn));
    // A heavier score still wins over a higher item level.
    g::Candidate blueHeavy = Make(1605, g::kQualityRare, 38, 55, kChest, kArmor, kPlate, 61);
    CHECK(g::Replaces(blueHeavy, wornGreen));
    // Lower score and lower item level: the worn piece stays.
    g::Candidate blueLight = Make(1606, g::kQualityRare, 30, 25, kChest, kArmor, kPlate, 59);
    CHECK(!g::Replaces(blueLight, wornGreen));
}

// What `replace` may still grant: with a worn piece the ranking holds the worn piece and every weaker piece after the improvements,
// so only the improvements may be attempted. The sequence that lost a better worn piece: the best piece A is refused by the core,
// the worn unique piece W is next (it can never be granted again), a worse piece B follows; only A may be attempted, so the worn
// piece is never displaced for B.
void TestReplaceNeverGrantsPastTheWornPiece()
{
    g::Candidate worn = Make(1800, g::kQualityRare, 40, 55, kChest, kArmor, kPlate, 100);
    g::Candidate best = Make(1801, g::kQualityRare, 41, 55, kChest, kArmor, kPlate, 150);
    g::Candidate worse = Make(1802, g::kQualityUncommon, 35, 30, kChest, kArmor, kPlate, 40);
    std::vector<g::Candidate> attempts = { best, worn, worse };
    std::vector<g::Candidate> grantable = g::GrantableAttempts(attempts, &worn);
    CHECK(grantable.size() == 1);
    CHECK(grantable[0].itemId == 1801);

    // An empty slot grants down the whole list, and an equal piece never churns the worn one.
    g::Candidate same = Make(1803, g::kQualityRare, 40, 55, kChest, kArmor, kPlate, 100);
    CHECK(g::GrantableAttempts({ best, same }, nullptr).size() == 2);
    CHECK(g::GrantableAttempts({ same }, &worn).empty());
}

void TestProficiency()
{
    // A mage wears cloth only: the plate piece never wins, however heavy its stats.
    {
        std::vector<g::Candidate> pool = {
            Make(1500, g::kQualityRare, 60, 55, kChest, kArmor, kPlate, 900),
            Make(1501, g::kQualityRare, 60, 55, kChest, kArmor, kCloth, 10),
        };
        CHECK(g::ChooseBest(pool, Slot(8, g::Role::Caster, 60, 4)) == 1501);
    }
    // A warrior wears mail below 40 and plate from 40.
    {
        std::vector<g::Candidate> low = {
            Make(1510, g::kQualityRare, 12, 10, kChest, kArmor, kPlate, 900),
            Make(1511, g::kQualityRare, 12, 10, kChest, kArmor, kMail, 10),
        };
        CHECK(g::ChooseBest(low, Slot(1, g::Role::Melee, 10, 4)) == 1511);
        std::vector<g::Candidate> high = {
            Make(1510, g::kQualityRare, 30, 35, kChest, kArmor, kPlate, 900),
            Make(1511, g::kQualityRare, 30, 35, kChest, kArmor, kMail, 10),
        };
        CHECK(g::ChooseBest(high, Slot(1, g::Role::Melee, 40, 4)) == 1510);
    }
    // A tank warrior takes the shield; a mage cannot use one.
    {
        std::vector<g::Candidate> pool = {
            Make(1520, g::kQualityRare, 60, 55, kInvShield, kArmor, kShield, 10),
            Make(1521, g::kQualityRare, 60, 55, kInvHoldable, kArmor, 0, 900),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Tank, 60, kOffhand)) == 1520);
        std::vector<g::Candidate> shieldOnly = { Make(1520, g::kQualityRare, 60, 55, kInvShield, kArmor, kShield, 10) };
        CHECK(g::ChooseBest(shieldOnly, Slot(8, g::Role::Caster, 60, kOffhand)) == 0);
    }
    // A two-hander in the main hand leaves no off-hand pick.
    {
        std::vector<g::Candidate> pool = { Make(1530, g::kQualityRare, 60, 55, kInvShield, kArmor, kShield, 10) };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Tank, 60, kOffhand, false, true)) == 0);
    }
}

void TestArmorFallback()
{
    // The test kit fills a slot from a lower armour type its class can still wear, but only when the spec's own type has no piece.
    g::Candidate clothShoulders = Make(1600, g::kQualityRare, 15, 9, 3, kArmor, kCloth);
    g::Context feralShoulders = Slot(11, g::Role::Tank, 10, 2);
    CHECK(!g::Eligible(clothShoulders, feralShoulders));
    CHECK(g::Eligible(clothShoulders, feralShoulders, true));
    // A priest's own type is cloth: no fallback needed, and leather never passes even with the fallback.
    CHECK(g::Eligible(clothShoulders, Slot(5, g::Role::Healer, 10, 2)));
    g::Candidate leatherShoulders = Make(1601, g::kQualityRare, 15, 9, 3, kArmor, kLeather);
    CHECK(!g::Eligible(leatherShoulders, Slot(5, g::Role::Healer, 10, 2), true));

    // A warrior falls back to cloth and leather below 40, and plate only once the level earns it.
    g::Candidate clothChest = Make(1610, g::kQualityRare, 12, 10, kChest, kArmor, kCloth);
    CHECK(!g::Eligible(clothChest, Slot(1, g::Role::Tank, 10, 4)));
    CHECK(g::Eligible(clothChest, Slot(1, g::Role::Tank, 10, 4), true));
    g::Candidate plateChest = Make(1611, g::kQualityRare, 30, 35, kChest, kArmor, kPlate);
    CHECK(!g::Eligible(plateChest, Slot(1, g::Role::Melee, 39, 4), true));
    CHECK(g::Eligible(plateChest, Slot(1, g::Role::Melee, 40, 4), true));
}

void TestLevelCap()
{
    // At level 10 the rare that needs 30 loses to the green that needs 10.
    {
        std::vector<g::Candidate> low = {
            Make(1600, g::kQualityRare, 12, 30, kChest, kArmor, kMail, 900),
            Make(1601, g::kQualityUncommon, 12, 10, kChest, kArmor, kMail, 1),
        };
        CHECK(g::ChooseBest(low, Slot(1, g::Role::Melee, 10, 4)) == 1601);
        std::vector<g::Candidate> high = {
            Make(1600, g::kQualityRare, 20, 30, kChest, kArmor, kMail, 900),
            Make(1601, g::kQualityUncommon, 20, 10, kChest, kArmor, kMail, 1),
        };
        CHECK(g::ChooseBest(high, Slot(1, g::Role::Melee, 30, 4)) == 1600);
    }
    // A missing stored requirement is derived from the item level (ilvl - 5): ilvl 16 needs 11, so level 10 may not wear it.
    {
        std::vector<g::Candidate> pool = {
            Make(1610, g::kQualityRare, 16, 0, kChest, kArmor, kMail, 900),
            Make(1611, g::kQualityUncommon, 12, 0, kChest, kArmor, kMail, 1),
        };
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 10, 4)) == 1611);
        CHECK(g::ChooseBest(pool, Slot(1, g::Role::Melee, 11, 4)) == 1610);
    }
}

void TestWords()
{
    g::Role role = g::Role::None;
    CHECK(g::ParseRole("TANK", role) && role == g::Role::Tank);
    CHECK(g::ParseRole("heal", role) && role == g::Role::Healer);
    CHECK(g::ParseRole("dps", role) && role == g::Role::Melee);
    CHECK(g::ParseRole("spell", role) && role == g::Role::Caster);
    CHECK(!g::ParseRole("party", role));
    CHECK(g::DefaultRole(8) == g::Role::Caster);
    CHECK(g::DefaultRole(1) == g::Role::Melee);
    CHECK(g::SpecForRole(1, g::Role::Tank) == "prot");
    CHECK(g::SpecForRole(5, g::Role::Caster) == "shadow");
    CHECK(g::SpecForRole(11, g::Role::Tank) == "feraltank");
    CHECK(g::SpecForRole(7, g::Role::Tank) == "shamantank");
    CHECK(std::string(g::RoleName(g::Role::Healer)) == "healer");
}

// `.tb gearup ... replace` destroys the piece its swap put in the bags, on a test or run bot only, and only when the character's account is a
// pool or test account (the `.tb create` rule, world::CreateAccountAllowed, read here for real). A plain upgrade keeps the piece it displaces,
// the sender's own character keeps its gear, a real player's bot (an owner's alt, a hire, a claim) keeps its gear, a quest item is never
// destroyed, and a character on any other account keeps its gear: `.tb login` takes any account, so a GM's login of a real player's alt is a
// host bot on that account. Soulbound is not a fact here: a soulbound piece on a test bot is destroyed too.
void TestReplacedPieceDestroy()
{
    CHECK(g::DestroysReplacedPiece(true, true, false, false, false, w::CreateAccountAllowed("TBPOOL0001", "")));
    CHECK(g::DestroysReplacedPiece(true, true, false, false, false, w::CreateAccountAllowed("tbtest1", "TBTEST1, TBTEST2")));
    CHECK(!g::DestroysReplacedPiece(true, true, false, false, false, w::CreateAccountAllowed("RealPlayer", "TBTEST1, TBTEST2")));
    CHECK(!g::DestroysReplacedPiece(true, true, false, false, false, w::CreateAccountAllowed("", "TBTEST1")));
    bool const allowed = w::CreateAccountAllowed("TBPOOL0001", "");
    CHECK(!g::DestroysReplacedPiece(false, true, false, false, false, allowed));
    CHECK(!g::DestroysReplacedPiece(true, false, false, false, false, allowed));
    CHECK(!g::DestroysReplacedPiece(true, true, true, false, false, allowed));
    CHECK(!g::DestroysReplacedPiece(true, true, false, true, false, allowed));
    CHECK(!g::DestroysReplacedPiece(true, true, false, false, true, allowed));
}
} // namespace

int main()
{
    TestRoleWeights();
    TestQualityAndDeterminism();
    TestWeaponChoice();
    TestOffhandRoom();
    TestSlotReservation();
    TestPairedSlots();
    TestImplicitCasterPower();
    TestImprovementBeforeQuality();
    TestTwoHandBeatsPair();
    TestReplacementRule();
    TestReplaceNeverGrantsPastTheWornPiece();
    TestProficiency();
    TestArmorFallback();
    TestLevelCap();
    TestWords();
    TestReplacedPieceDestroy();

    if (g_fail)
    {
        std::printf("test_gearup_pure: %d checks, %d failed\n", g_checks, g_fail);
        return 1;
    }
    std::printf("test_gearup_pure: %d checks passed\n", g_checks);
    return 0;
}
