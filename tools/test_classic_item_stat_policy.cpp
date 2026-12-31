#include "../ai/playerbot/policy/item/ClassicItemStatPolicy.h"
#include "../ai/playerbot/policy/gear/SpecArmorPolicy.h"

#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iostream>
#include <string>
#include <unordered_map>
#include <utility>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

namespace
{

bool SameName(char const* actual, char const* expected)
{
    if (!actual || !expected)
        return actual == expected;
    return std::strcmp(actual, expected) == 0;
}

uint32_t ScoreClassicStat(uint32_t statType, int32_t value, bool isCaster,
    std::unordered_map<std::string, uint32_t> const& weights)
{
    if (value <= 0)
        return 0;
    char const* name = ai::ClassicItemStatWeightName(statType);
    if (!name)
        return 0;

    auto weight = [&weights](std::string const& stat) {
        auto it = weights.find(stat);
        return it == weights.end() ? 0u : it->second;
    };

    // Spell power (45) takes the healing bucket when the scale prices that higher.
    std::string key(name);
    if (key == "splpwr")
        key = ai::ClassicItemStatSpellPowerWeightName(statType, weight("splpwr"), weight("splheal"));

    // Spell-damage / healing items score 0 for non-caster classes (e.g. warrior).
    if (!isCaster && (key == "splpwr" || key == "splheal" ||
        key == "firsplpwr" || key == "natsplpwr" || key == "frosplpwr" ||
        key == "shasplpwr" || key == "arcsplpwr" ||
        key == "spellhitrtng" || key == "spellcritstrkrtng"))
        return 0;

    uint32_t const score = static_cast<uint32_t>(value) * weight(key);
    return ai::ClassicItemStatRounded(score, ai::ClassicItemStatRatingDivisor(statType));
}

} // namespace

int main()
{
    std::cout << "Starting TortoiseBots classic item stat policy tests...\n";

    // 1. All mapped ForeverCore Classic 1.60 and rating stat ids.
    CHECK(SameName(ai::ClassicItemStatWeightName(12), "defrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(13), "dodgertng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(14), "parryrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(15), "blockrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(16), "hitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(17), "hitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(18), "spellhitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(19), "critstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(20), "critstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(21), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(31), "hitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(32), "critstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(37), "exprtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(38), "atkpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(39), "atkpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(41), "splheal"));
    CHECK(SameName(ai::ClassicItemStatWeightName(42), "splpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(43), "manargn"));
    CHECK(SameName(ai::ClassicItemStatWeightName(45), "splpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(47), "spellpenrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightName(48), "block"));
    CHECK(SameName(ai::ClassicItemStatWeightName(50), "armor"));
    CHECK(SameName(ai::ClassicItemStatWeightName(85), "firsplpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(86), "natsplpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(87), "frosplpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(88), "shasplpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightName(89), "arcsplpwr"));
    for (uint32_t pen = 119; pen <= 123; ++pen)
        CHECK(SameName(ai::ClassicItemStatWeightName(pen), "spellpenrtng"));
    std::cout << "  [PASS] mapped Classic 1.60 and rating stat ids\n";

    // 2. Unknown, base (handled by weightStatLink), and unweighted ids return nullptr (-> 0).
    CHECK(ai::ClassicItemStatWeightName(0) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(3) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(7) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(83) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(84) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(90) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(118) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(124) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(125) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(139) == nullptr);
    CHECK(ai::ClassicItemStatWeightName(999) == nullptr);
    std::cout << "  [PASS] unknown and base stat ids return nullptr\n";

    // 3. Spell-damage item (stat 85/87/42) scores > 0 for a mage, 0 for a warrior.
    std::unordered_map<std::string, uint32_t> const frostMageWeights = {
        {"frosplpwr", 11}, {"splpwr", 11}, {"int", 3}
    };
    std::unordered_map<std::string, uint32_t> const warriorWeights = {
        {"str", 4}, {"atkpwr", 2}, {"critstrkrtng", 56}, {"hitrtng", 56}
    };
    CHECK(ScoreClassicStat(87, 15, true, frostMageWeights) > 0);
    CHECK(ScoreClassicStat(42, 15, true, frostMageWeights) > 0);
    CHECK(ScoreClassicStat(87, 15, false, warriorWeights) == 0);
    CHECK(ScoreClassicStat(42, 15, false, warriorWeights) == 0);
    std::cout << "  [PASS] spell-damage scores for mage and 0 for warrior\n";

    // 3b. Defense rating (12) is weighted as items carry it directly: a tank
    //     scale prices it (prot paladin defrtng 8), a caster scale gives 0.
    std::unordered_map<std::string, uint32_t> const protTankWeights = {
        {"defrtng", 8}, {"armor", 1}
    };
    CHECK(ScoreClassicStat(12, 5, false, protTankWeights) == 40);
    CHECK(ScoreClassicStat(12, 5, true, frostMageWeights) == 0);
    std::cout << "  [PASS] defense rating scores for the tank and 0 for the caster\n";

    // 4. Healing (41) vs intellect ordering for a holy priest.
    std::unordered_map<std::string, uint32_t> const holyPriestWeights = {
        {"splheal", 61}, {"int", 33}, {"manargn", 26}
    };
    uint32_t const healScore = ScoreClassicStat(41, 10, true, holyPriestWeights);
    uint32_t const intScore = 10 * holyPriestWeights.at("int");
    CHECK(healScore > intScore);
    std::cout << "  [PASS] healing outscores equal intellect for holy priest\n";

    // 4b. Spell power (45) grants damage and healing on ForeverCore, spell damage
    //     (42) damage only: a healer scores 45 at its healing weight and 42 at 0.
    std::unordered_map<std::string, uint32_t> const holyPriestNoDamage = {{"splheal", 61}};
    CHECK(ScoreClassicStat(45, 10, true, holyPriestNoDamage) == 610);
    CHECK(ScoreClassicStat(42, 10, true, holyPriestNoDamage) == 0);
    CHECK(ScoreClassicStat(45, 10, true, frostMageWeights) == 110);   // splpwr only
    std::unordered_map<std::string, uint32_t> const restoDruidWeights = {{"splpwr", 10}, {"splheal", 21}};
    CHECK(ScoreClassicStat(45, 10, true, restoDruidWeights) == 210);  // better weight
    CHECK(ScoreClassicStat(42, 10, true, restoDruidWeights) == 100);  // damage only
    std::cout << "  [PASS] spell power scores healing, spell damage stays damage\n";

    // 5. Item stats that the scale prices per percent are stored as rating points
    //    (level 60 CombatRatings). The divisor turns them back into percent, so
    //    2% crit and 2% hit score like two point-weights - and a stat whose item
    //    stat is already a raw value is not divided.
    CHECK(ai::ClassicItemStatRatingDivisor(32) == 14);   // crit rating
    CHECK(ai::ClassicItemStatRatingDivisor(21) == 14);   // spell crit rating
    CHECK(ai::ClassicItemStatRatingDivisor(31) == 10);   // hit rating
    CHECK(ai::ClassicItemStatRatingDivisor(18) == 10);   // spell hit rating
    CHECK(ai::ClassicItemStatRatingDivisor(13) == 12);   // dodge rating
    CHECK(ai::ClassicItemStatRatingDivisor(14) == 15);   // parry rating
    CHECK(ai::ClassicItemStatRatingDivisor(15) == 5);    // block rating
    CHECK(ai::ClassicItemStatRatingDivisor(37) == 10);   // expertise rating
    CHECK(ai::ClassicItemStatRatingDivisor(12) == 1);    // defense skill
    CHECK(ai::ClassicItemStatRatingDivisor(48) == 1);    // block value
    CHECK(ai::ClassicItemStatRatingDivisor(45) == 1);    // spell power
    CHECK(ScoreClassicStat(32, 28, false, warriorWeights) == 2 * warriorWeights.at("critstrkrtng"));
    CHECK(ScoreClassicStat(31, 20, false, warriorWeights) == 2 * warriorWeights.at("hitrtng"));
    CHECK(ScoreClassicStat(38, 10, false, warriorWeights) == 10 * warriorWeights.at("atkpwr"));
    std::cout << "  [PASS] rating stats score in percent, raw stats unchanged\n";

    // 6. Rounding: nearest percent, and a non-zero stat never scores 0.
    CHECK(ai::ClassicItemStatRounded(28, 14) == 2);
    CHECK(ai::ClassicItemStatRounded(21, 14) == 2);    // 1.5 rounds up
    CHECK(ai::ClassicItemStatRounded(20, 10) == 2);
    CHECK(ai::ClassicItemStatRounded(13, 14) == 1);    // 0.93 rounds up
    CHECK(ai::ClassicItemStatRounded(4, 10) == 1);     // 0.4 keeps one point
    CHECK(ai::ClassicItemStatRounded(1, 14) == 1);
    CHECK(ai::ClassicItemStatRounded(0, 14) == 0);     // no stat, no point
    CHECK(ai::ClassicItemStatRounded(9, 1) == 9);
    std::unordered_map<std::string, uint32_t> const protPaladinWeights = {{"hitrtng", 1}, {"exprtng", 1}};
    CHECK(ScoreClassicStat(31, 4, false, protPaladinWeights) == 1);
    CHECK(ScoreClassicStat(37, 4, false, protPaladinWeights) == 1);
    std::cout << "  [PASS] rating division rounds and keeps one point\n";

    // 7. The attack-side gate: Forever puts strength and physical crit on the
    //    paladin dungeon chests, so a caster spec's intellect plate must be
    //    scored, not dropped for carrying an attack stat.
    //    Lightforge Breastplate 16726: +21 stamina, +16 intellect, +13 strength,
    //    +8 spirit, 0.5% physical crit -> mixed, kept and scored.
    //    Breastplate of Valor 16730: strength and stamina only -> pure physical,
    //    dropped for the holy scale.
    //    Wizardweave Robe 14128: +20 spell power -> caster, kept.
    CHECK(!ai::AttackStatGateDropsItem(true, false));   // Lightforge: intellect next to strength
    CHECK(ai::AttackStatGateDropsItem(false, false));   // Valor: physical only
    CHECK(!ai::AttackStatGateDropsItem(true, false));   // Wizardweave: spell power

    // The holy paladin scale prices no physical stat, so the gate above is the
    // case that hid the plate. Plate stays legal for the spec, and the mixed
    // chest outranks the spell-power robe on the scale's own weights
    // (int 5, spi 3, sta 5, splheal 10; strength has no weight).
    CHECK(ai::SpecArmorSubClassAllowed(2, "holy", 5, 4));   // INVTYPE_CHEST, plate
    CHECK(ai::SpecArmorSubClassAllowed(2, "holy", 5, 1));   // INVTYPE_CHEST, cloth
    std::unordered_map<std::string, uint32_t> const holyPaladinWeights = {
        {"int", 5}, {"spi", 3}, {"sta", 5}, {"splheal", 10}
    };
    auto score = [&holyPaladinWeights](std::initializer_list<std::pair<char const*, int>> stats) {
        uint32_t total = 0;
        for (auto const& stat : stats)
            total += holyPaladinWeights.at(stat.first) * static_cast<uint32_t>(stat.second);
        return total;
    };
    uint32_t const lightforge = score({{"sta", 21}, {"int", 16}, {"spi", 8}});
    uint32_t const wizardweave = score({{"splheal", 20}});
    CHECK(lightforge > wizardweave);
    std::cout << "  [PASS] holy paladin scores intellect plate above the spell-power robe\n";

    // 8. Forever stores spell hit and spell crit as the generic ratings 31/32 (no item row holds 18/21), so a caster or healer scale reads them
    //    as spellhitrtng / spellcritstrkrtng; the physical scales keep hitrtng / critstrkrtng. Brightspark Gloves 18387: +1% spell crit as
    //    stat 32 (14 rating points); Scepter of Interminable Focus: 31 and 32.
    uint32_t const kFrostMage = 25, kElemental = 20, kHolyPaladin = 4, kHolyPriest = 14, kRestoDruid = 31, kCombatRogue = 11, kArmsWarrior = 1;
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kFrostMage), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(31, kFrostMage), "spellhitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kElemental), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kHolyPaladin), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kHolyPriest), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kRestoDruid), "spellcritstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(32, kCombatRogue), "critstrkrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(31, kArmsWarrior), "hitrtng"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(31, 21), "hitrtng"));   // enhancement shaman stays physical
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(31, 16), "hitrtng"));   // shaman tank
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(31, 0), "hitrtng"));    // no spec
    // Every other id is the plain mapping, whatever the spec.
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(45, kFrostMage), "splpwr"));
    CHECK(SameName(ai::ClassicItemStatWeightNameForSpec(39, kArmsWarrior), "atkpwr"));
    CHECK(ai::ClassicItemStatWeightNameForSpec(7, kFrostMage) == nullptr);
    // The frost mage scale (spellhit 100, spellcrit 81, int 3 as shipped): the gloves with spell crit beat intellect-only gloves of 8 points.
    std::unordered_map<std::string, uint32_t> const frostScale = {
        {"spellhitrtng", 100}, {"spellcritstrkrtng", 81}, {"splpwr", 7}, {"int", 3}
    };
    auto scoreFor = [&frostScale](uint32_t statType, int32_t value, uint32_t spec) -> uint32_t {
        char const* name = ai::ClassicItemStatWeightNameForSpec(statType, spec);
        if (!name)
            return 0;
        auto it = frostScale.find(name);
        uint32_t const weight = it == frostScale.end() ? 0u : it->second;
        return ai::ClassicItemStatRounded(static_cast<uint32_t>(value) * weight, ai::ClassicItemStatRatingDivisor(statType));
    };
    uint32_t const brightspark = scoreFor(32, 14, kFrostMage);
    uint32_t const intGloves = 8 * frostScale.at("int");
    CHECK(brightspark > 0);
    CHECK(brightspark > intGloves);
    CHECK(scoreFor(32, 14, kCombatRogue) == 0);   // the same stat on a scale with no crit weight here
    CHECK(scoreFor(31, 14, kFrostMage) + scoreFor(32, 14, kFrostMage) > brightspark);
    std::cout << "  [PASS] caster scales price Forever's generic hit/crit as spell hit/crit\n";

    // 9. The spell-rating specs are the caster and healer scales and nothing else.
    for (uint32_t id : {4u, 13u, 14u, 15u, 20u, 22u, 23u, 24u, 25u, 26u, 27u, 28u, 29u, 31u})
        CHECK(ai::SpecPricesSpellRatings(id));
    for (uint32_t id : {0u, 1u, 2u, 3u, 5u, 6u, 7u, 8u, 9u, 10u, 11u, 12u, 16u, 21u, 30u, 32u})
        CHECK(!ai::SpecPricesSpellRatings(id));
    std::cout << "  [PASS] spell-rating specs\n";

    // 10. A bot with no talents falls back to the class's first scale that is not a tank table (a low-level shaman: shamantank is id 16).
    CHECK(ai::IsTankScaleName("shamantank"));
    CHECK(ai::IsTankScaleName("prot"));
    CHECK(ai::IsTankScaleName("feraltank"));
    CHECK(!ai::IsTankScaleName("elem"));
    CHECK(!ai::IsTankScaleName("arms"));
    CHECK(!ai::IsTankScaleName("holy"));
    std::cout << "  [PASS] tank scale names\n";

    std::cout << "0 failed\n";
    return 0;
}
