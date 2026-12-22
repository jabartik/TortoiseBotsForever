#include <cassert>
#include <cmath>
#include <cstring>
#include <vector>
#include "../ai/playerbot/policy/rpg/CampPolicy.h"

using namespace TortoiseBots;

int main()
{
    // Capital zones blocked
    assert(IsCampBlockedZone(1519));
    assert(IsCampBlockedZone(1637));
    assert(IsCampBlockedZone(1497));
    assert(IsCampBlockedZone(1537));
    assert(IsCampBlockedZone(1657));
    assert(IsCampBlockedZone(1638));
    assert(!IsCampBlockedZone(40));   // Westfall
    assert(!IsCampBlockedZone(33));   // Stranglethorn Vale

    // The three WoW Forever fires
    assert(IsCampFireSpell(1307227));
    assert(IsCampFireSpell(1307252));
    assert(IsCampFireSpell(1307237));
    assert(!IsCampFireSpell(818));

    // Best fire by Cooking rank
    std::vector<CampFireKit> kits = {
        { 1307227, 279981, 1229737, 185, 1 },
        { 1307252, 279961, 1283400, 185, 90 },
        { 1307237, 279974, 1291341, 185, 220 },
    };
    assert(PickBestFireKit(kits, 185, 0) == -1);
    assert(PickBestFireKit(kits, 185, 1) == 0);
    assert(PickBestFireKit(kits, 185, 89) == 0);
    assert(PickBestFireKit(kits, 185, 90) == 1);
    assert(PickBestFireKit(kits, 185, 219) == 1);
    assert(PickBestFireKit(kits, 185, 300) == 2);
    assert(PickBestFireKit(kits, 171, 300) == -1);
    assert(PickBestFireKit({}, 185, 300) == -1);
    std::vector<CampFireKit> noItem = { { 1307227, 0, 0, 185, 1 } };
    assert(PickBestFireKit(noItem, 185, 300) == -1);

    // Time of day
    assert(IsCampNightHour(21));
    assert(IsCampNightHour(23));
    assert(IsCampNightHour(0));
    assert(IsCampNightHour(5));
    assert(!IsCampNightHour(6));
    assert(!IsCampNightHour(12));
    assert(!IsCampNightHour(20));
    assert(EffectiveCampChancePct(15, 30, false) == 15);
    assert(EffectiveCampChancePct(15, 30, true) == 30);

    // Rolls
    assert(!CampRollPasses(0, 0));
    assert(CampRollPasses(100, 99));
    assert(CampRollPasses(30, 29));
    assert(!CampRollPasses(30, 30));

    // Eligibility
    assert(IsBotEligibleForCamp(true, true, false, false, false, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(false, true, false, false, false, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(true, false, false, false, false, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(true, true, true, false, false, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(true, true, false, true, false, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(true, true, false, false, true, 20, 10, false, false));
    assert(!IsBotEligibleForCamp(true, true, false, false, false, 9, 10, false, false));
    assert(!IsBotEligibleForCamp(true, true, false, false, false, 20, 10, true, false));
    assert(!IsBotEligibleForCamp(true, true, false, false, false, 20, 10, false, true));

    // Per-bot cooldown, with a wrapping millisecond clock
    assert(IsCampCooldownOver(1000, 0, 60));
    assert(IsCampCooldownOver(1000, 500, 0));
    assert(!IsCampCooldownOver(1000 + 59u * 60000u, 1000, 60));
    assert(IsCampCooldownOver(1000 + 60u * 60000u, 1000, 60));
    assert(!IsCampCooldownOver(100u, 0xFFFFFF00u, 60));

    CampPlaceFacts good;
    good.eligible = true;
    CampPlaceFacts water = good;
    water.inWater = true;
    CampPlaceFacts indoors = good;
    indoors.outdoors = false;
    CampPlaceFacts city = good;
    city.blockedZone = true;
    assert(CampPlaceOk(good));
    assert(!CampPlaceOk(water) && !CampPlaceOk(indoors) && !CampPlaceOk(city));
    assert(!CampPlaceOk(CampPlaceFacts{}));

    // Light at a spot
    assert(ShouldLightCampAtSpot(good, false, true, true, true, 100, 0));
    assert(!ShouldLightCampAtSpot(good, true, true, true, true, 100, 0));    // a fire is there already
    assert(!ShouldLightCampAtSpot(good, false, false, true, true, 100, 0));  // no Cooking
    assert(!ShouldLightCampAtSpot(good, false, true, false, true, 100, 0));  // fire spell cooling down
    assert(!ShouldLightCampAtSpot(good, false, true, true, false, 100, 0));  // own cooldown
    assert(!ShouldLightCampAtSpot(water, false, true, true, true, 100, 0));
    assert(ShouldLightCampAtSpot(good, false, true, true, true, 15, 14));
    assert(!ShouldLightCampAtSpot(good, false, true, true, true, 15, 15));

    // Join a fire
    assert(ShouldJoinCamp(good, false, false, 600, 30, 0));
    assert(ShouldJoinCamp(good, false, true, 0, 30, 0));       // a world fire never runs out
    assert(!ShouldJoinCamp(good, true, false, 600, 100, 0));   // still has the last camp's buffs
    assert(!ShouldJoinCamp(good, false, false, 59, 100, 0));   // not one full rest left
    assert(ShouldJoinCamp(good, false, false, 60, 100, 0));
    assert(!ShouldJoinCamp(good, false, false, 600, 30, 30));
    assert(!ShouldJoinCamp(indoors, false, false, 600, 100, 0));

    // Roadside fire
    assert(ShouldStartRoadsideCamp(true, good, true, false, false, true, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(false, good, true, false, false, true, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(true, good, false, false, false, true, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(true, good, true, true, false, true, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(true, good, true, false, true, true, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(true, good, true, false, false, false, true, true, 100, 0));
    assert(!ShouldStartRoadsideCamp(true, city, true, false, false, true, true, true, 100, 0));

    // Join sit duration: never under one rest
    assert(ComputeJoinSitDurationMs(60, 180, 0) == 60000);
    assert(ComputeJoinSitDurationMs(60, 180, 120) == 180000);
    assert(ComputeJoinSitDurationMs(10, 10, 5) == 60000);
    for (uint32_t r = 0; r < 500; ++r)
    {
        uint32_t ms = ComputeJoinSitDurationMs(60, 180, r);
        assert(ms >= 60000 && ms <= 180000);
    }

    // A camp lasts no longer than its fire
    assert(ClampStayToFireMs(900000, false, 600) == 600000);
    assert(ClampStayToFireMs(900000, false, 1200) == 900000);
    assert(ClampStayToFireMs(900000, true, 0) == 900000);
    assert(ClampStayToFireMs(900000, false, 0) == 0);

    // Move and cast waits
    assert(ShouldFinishCampMove(1.0f, 1.5f, 0, 20000));
    assert(!ShouldFinishCampMove(5.0f, 1.5f, 100, 20000));
    assert(ShouldFinishCampMove(5.0f, 1.5f, 20000, 20000));
    assert(EvaluateFireCastWait(false, true, 0, 15000) == CampCastWaitResult::Complete);
    assert(EvaluateFireCastWait(true, false, 5000, 15000) == CampCastWaitResult::Wait);
    assert(EvaluateFireCastWait(true, false, 15000, 15000) == CampCastWaitResult::Failed);
    assert(EvaluateFireCastWait(false, false, 500, 15000) == CampCastWaitResult::Wait);
    assert(EvaluateFireCastWait(false, false, 2000, 15000) == CampCastWaitResult::Failed);

    // A seat faces the fire
    CampPoint seat = ComputeSeatPoint(10.0f, 20.0f, 5.0f, 0.0f, 3.0f);
    assert(std::fabs(seat.x - 13.0f) < 0.001f && std::fabs(seat.y - 20.0f) < 0.001f && seat.z == 5.0f);
    assert(std::fabs(std::fabs(seat.o) - 3.14159265f) < 0.001f);
    CampPoint seat2 = ComputeSeatPoint(0.0f, 0.0f, 0.0f, 1.5707963f, 4.0f);
    assert(std::fabs(seat2.x) < 0.001f && std::fabs(seat2.y - 4.0f) < 0.001f);
    assert(IsCampTerrainLevel(10.0f, 12.9f));
    assert(!IsCampTerrainLevel(10.0f, 13.1f));

    // When a camp ends
    assert(!ShouldAbandonCamp(false, true, true, true, 1000, 900000, false));
    assert(ShouldAbandonCamp(true, true, true, true, 1000, 900000, false));
    assert(ShouldAbandonCamp(false, false, true, true, 1000, 900000, false));
    assert(ShouldAbandonCamp(false, true, false, true, 1000, 900000, false));
    assert(ShouldAbandonCamp(false, true, true, false, 1000, 900000, false));
    assert(ShouldAbandonCamp(false, true, true, true, 900000, 900000, false));
    assert(ShouldAbandonCamp(false, true, true, true, 1000, 900000, true));
    assert(!ShouldAbandonCamp(false, true, true, true, 5000000, 0, false));

    // Seated emotes never stand the bot up
    for (uint32_t r = 0; r < 50; ++r)
    {
        uint32_t e = PickSeatedCampEmote(r);
        assert(e == 1 || e == 6 || e == 7 || e == 11);
    }

    // Greeting
    assert(ShouldGreetPlayerAtCamp(10000, 0, 0, 120000));
    assert(!ShouldGreetPlayerAtCamp(10000, 5000, 0, 120000));
    assert(!ShouldGreetPlayerAtCamp(10000, 0, 5000, 120000));
    assert(ShouldGreetPlayerAtCamp(200000, 5000, 5000, 120000));
    assert(!ShouldSayCampLine(0, 0));
    assert(ShouldSayCampLine(100, 99));
    for (uint32_t r = 0; r < 10; ++r)
        assert(std::strlen(PickCampGreetingLine(r)) > 0);

    // Nearest spot
    std::vector<CampSpotCoord> spots = {
        { 1, 0, 100.0f, 100.0f, 0.0f },
        { 2, 0, 20.0f, 0.0f, 0.0f },
        { 3, 1, 1.0f, 0.0f, 0.0f },
    };
    assert(PickNearestCampSpotIndex(0, 0.0f, 0.0f, 0.0f, 40.0f, spots) == 1);
    assert(PickNearestCampSpotIndex(0, 0.0f, 0.0f, 0.0f, 10.0f, spots) == -1);
    assert(PickNearestCampSpotIndex(1, 0.0f, 0.0f, 0.0f, 10.0f, spots) == 2);
    assert(PickNearestCampSpotIndex(2, 0.0f, 0.0f, 0.0f, 1000.0f, spots) == -1);

        // Camp features: the best missing one the bot's skills reach
    {
        CampFeatureKit chair;   chair.placementSpell = 1307229; chair.itemId = 279979; chair.skillId = 393; chair.requiredRank = 20; chair.entry = 612275;
        CampFeatureKit guide;   guide.placementSpell = 1307243; guide.itemId = 279969; guide.skillId = 393; guide.requiredRank = 140; guide.entry = 612088; guide.replaces[0] = 612275;
        CampFeatureKit kit;     kit.placementSpell = 1307244; kit.itemId = 279968; kit.skillId = 129; kit.requiredRank = 20; kit.entry = 651953;
        CampFeatureKit rbot;    rbot.placementSpell = 1307266; rbot.itemId = 279950; rbot.skillId = 202; rbot.requiredRank = 20; rbot.entry = 242498; rbot.isCreature = true;
        CampFeatureKit banner;  banner.placementSpell = 1307239; banner.itemId = 279973; banner.skillId = 197; banner.requiredRank = 20; banner.entry = 612350; banner.raceMask = 0x1;
        std::vector<CampFeatureKit> fk = { chair, guide, kit, rbot, banner };
        auto ranks = [](uint32_t skinning, uint32_t firstAid, uint32_t eng, uint32_t tailor)
        {
            return [=](uint32_t skill) -> uint32_t
            {
                return skill == 393 ? skinning : skill == 129 ? firstAid : skill == 202 ? eng : skill == 197 ? tailor : 0;
            };
        };
        CampFeatureFacts empty; empty.limit = 3;

        assert(PickCampFeature(fk, ranks(0, 0, 0, 0), 1, empty).verdict == CampFeatureVerdict::NoSkill);
        assert(PickCampFeature(fk, ranks(19, 0, 0, 0), 1, empty).verdict == CampFeatureVerdict::NoSkill);
        CampFeaturePick p = PickCampFeature(fk, ranks(20, 0, 0, 0), 1, empty);
        assert(p.verdict == CampFeatureVerdict::Place && p.index == 0 && !p.replaces);
        // 140 skinning: the Field Guide, the higher tier
        p = PickCampFeature(fk, ranks(140, 0, 0, 0), 1, empty);
        assert(p.verdict == CampFeatureVerdict::Place && p.index == 1);
        // a chair stands: the guide replaces it, even with the fire full
        CampFeatureFacts full; full.limit = 3; full.placed = 3; full.objects = { 612275, 1, 2 };
        p = PickCampFeature(fk, ranks(140, 0, 0, 0), 1, full);
        assert(p.verdict == CampFeatureVerdict::Place && p.index == 1 && p.replaces);
        // the guide stands: a 20 skinner adds nothing (its chair's upgrade is there)
        CampFeatureFacts withGuide; withGuide.limit = 3; withGuide.placed = 1; withGuide.objects = { 612088 };
        assert(PickCampFeature(fk, ranks(20, 0, 0, 0), 1, withGuide).verdict == CampFeatureVerdict::NothingNew);
        // a full fire and only new features: no free slot
        CampFeatureFacts fullOther; fullOther.limit = 3; fullOther.placed = 3; fullOther.objects = { 9, 8, 7 };
        assert(PickCampFeature(fk, ranks(20, 20, 0, 0), 1, fullOther).verdict == CampFeatureVerdict::NoFreeSlot);
        // a world fire has no limit
        CampFeatureFacts world; world.limit = 0; world.placed = 12;
        assert(PickCampFeature(fk, ranks(0, 20, 0, 0), 1, world).verdict == CampFeatureVerdict::Place);
        // two professions: the one missing at the camp
        CampFeatureFacts haveKit; haveKit.limit = 3; haveKit.placed = 1; haveKit.objects = { 651953 };
        p = PickCampFeature(fk, ranks(20, 20, 0, 0), 1, haveKit);
        assert(p.verdict == CampFeatureVerdict::Place && p.index == 0);
        // a creature feature counts as present only among creatures
        CampFeatureFacts botThere; botThere.limit = 5; botThere.placed = 1; botThere.creatures = { 242498 };
        assert(PickCampFeature(fk, ranks(0, 0, 20, 0), 1, botThere).verdict == CampFeatureVerdict::NothingNew);
        CampFeatureFacts goSameId; goSameId.limit = 5; goSameId.objects = { 242498 };
        assert(PickCampFeature(fk, ranks(0, 0, 20, 0), 1, goSameId).verdict == CampFeatureVerdict::Place);
        // the race-bound banner: only for its races
        assert(PickCampFeature(fk, ranks(0, 0, 0, 20), 0x1, empty).index == 4);
        assert(PickCampFeature(fk, ranks(0, 0, 0, 20), 0x2, empty).verdict == CampFeatureVerdict::NoSkill);

        assert(CampCooldownMinutes(0) == 0);
        assert(CampCooldownMinutes(1) == 1);
        assert(CampCooldownMinutes(60000) == 1);
        assert(CampCooldownMinutes(60001) == 2);
        assert(CampCooldownMinutes(37 * 60000) == 37);

        assert(PickPartyFireLighter({ 50, 220, 90 }, { true, true, true }) == 1);
        assert(PickPartyFireLighter({ 50, 220, 90 }, { true, false, true }) == 2);
        assert(PickPartyFireLighter({ 50 }, { false }) == -1);
        assert(PickPartyFireLighter({}, {}) == -1);

        // 3D fire placement range clamp on sloped ground
        float h = 0.0f, dz = 0.0f;
        AdjustFirePlaceOffset(2.0f, 3.0f, 0.5f, h, dz);
        assert(std::fabs(h - 2.5f) < 0.001f && std::fabs(dz - 0.5f) < 0.001f);
        AdjustFirePlaceOffset(2.0f, 3.0f, 1.8f, h, dz);
        assert(std::fabs(dz - 1.8f) < 0.001f && std::sqrt(h * h + dz * dz) >= 2.0f && std::sqrt(h * h + dz * dz) <= 3.0f);
        AdjustFirePlaceOffset(2.0f, 3.0f, 2.7f, h, dz);
        assert(std::fabs(h - 2.5f) < 0.001f && dz == 0.0f);

        // The upgrade a player chose by name.
        {
            std::vector<CampFeatureKit> nk = {
                { 1, 2001, 186, 1, 0, 100, false, { 0, 0 }, 0, "Lodestone" },
                { 2, 2002, 186, 150, 0, 101, false, { 100, 0 }, 0, "Molten Foundry" },
                { 4, 2004, 182, 1, 0, 200, false, { 0, 0 }, 0, "Rock Garden" },
            };
            auto rank = [](uint32_t id) -> uint32_t { return id == 186 ? 300 : id == 182 ? 50 : 0; };
            CampFeatureFacts none; none.limit = 3;
            CampFeaturePick n = PickNamedCampFeature(nk, rank, 1, none, "rock garden");
            assert(n.verdict == CampFeatureVerdict::Place && n.index == 2);
            assert(PickCampFeature(nk, rank, 1, none).index == 1);
            assert(PickNamedCampFeature(nk, rank, 1, none, "Anvil").verdict == CampFeatureVerdict::NoSkill);
            CampFeatureFacts foundry; foundry.limit = 3; foundry.placed = 1; foundry.objects = { 101 };
            assert(PickNamedCampFeature(nk, rank, 1, foundry, "Lodestone").verdict == CampFeatureVerdict::NothingNew);
            CampFeatureFacts fullFire; fullFire.limit = 3; fullFire.placed = 3; fullFire.objects = { 7, 8, 9 };
            assert(PickNamedCampFeature(nk, rank, 1, fullFire, "Rock Garden").verdict == CampFeatureVerdict::NoFreeSlot);
        }

        // Camp summary formatting (#1311): Mining 300 + Cooking 120 -> "Journeyman fire · Molten Foundry T3"
        std::vector<CampFireKit> fkits = {
            { CAMP_FIRE_SPELL_BASIC, 1001, 0, 185, 1 },
            { CAMP_FIRE_SPELL_JOURNEYMAN, 1002, 0, 185, 90 },
            { CAMP_FIRE_SPELL_EXPERT, 1003, 0, 185, 220 },
        };
        std::vector<CampFeatureKit> ckits = {
            { 1, 2001, 186, 1, 0, 100, false, { 0, 0 }, 0, "Lodestone" },
            { 2, 2002, 186, 150, 0, 101, false, { 100, 0 }, 0, "Smelting Brazier" },
            { 3, 2003, 186, 250, 0, 102, false, { 101, 0 }, 0, "Molten Foundry" },
            { 4, 2004, 182, 1, 0, 200, false, { 0, 0 }, 0, "Rock Garden" },
        };
        auto sk = [](uint32_t cook, uint32_t mine, uint32_t herb) {
            return [=](uint32_t id) -> uint32_t {
                if (id == 185) return cook;
                if (id == 186) return mine;
                if (id == 182) return herb;
                return 0;
            };
        };
        assert(FormatBotCampSummary(fkits, ckits, sk(120, 300, 0), 1) == "Journeyman fire \xC2\xB7 Molten Foundry T3");
        assert(FormatBotCampSummary(fkits, ckits, sk(120, 50, 50), 1) == "Journeyman fire \xC2\xB7 Rock Garden / Lodestone T1");
        assert(FormatBotCampSummary(fkits, ckits, sk(220, 0, 0), 1) == "Expert fire");
        assert(FormatBotCampSummary(fkits, ckits, sk(0, 300, 0), 1) == "Molten Foundry T3");
        assert(FormatBotCampSummary(fkits, ckits, sk(0, 0, 0), 1).empty());
    }

    return 0;
}
