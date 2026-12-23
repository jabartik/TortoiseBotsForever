// Standalone test of the dungeon-finder fill's decisions (forever/src/host/TbLfgFillPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_lfg_fill_policy.cpp -o /tmp/test_lfg_fill_policy && /tmp/test_lfg_fill_policy
//
// The cases are the ones a live fill depends on: the party the core's finder asks for (1 tank, 1 healer, 3 damage), the
// eligibility list of the Group Finder fill, the two role layers, the natural-spec rule and its borrowing switch, the
// preference order of two eligible bots, and when the fill lets a party go.
#include "forever/src/host/TbLfgFillPure.h"

#include <cstdio>
#include <string>
#include <vector>

namespace lfg = TortoiseBots::lfgfill;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

static std::string Slots(std::vector<std::uint8_t> const& roles)
{
    std::string out;
    for (std::uint8_t role : roles)
        out += (out.empty() ? "" : ",") + std::string(lfg::RoleName(role));
    return out;
}

static lfg::CandidateFacts EligibleBot()
{
    lfg::CandidateFacts bot;
    bot.inWorld = true;
    bot.free = true;
    bot.hasBrain = true;
    bot.alive = true;
    bot.level = 40;
    bot.team = 469;
    bot.classId = 1;                  // warrior
    bot.naturalRoles = lfg::RoleTank;
    return bot;
}

int main()
{
    // ---- roles: the words, the names and the two bit layers ----
    CHECK(lfg::RoleOf("tank") == lfg::RoleTank);
    CHECK(lfg::RoleOf("heal") == lfg::RoleHealer);
    CHECK(lfg::RoleOf("healer") == lfg::RoleHealer);
    CHECK(lfg::RoleOf("dps") == lfg::RoleDps);
    CHECK(lfg::RoleOf("damage") == lfg::RoleDps);
    CHECK(lfg::RoleOf("paladin") == lfg::RoleNone);
    CHECK(std::string(lfg::RoleName(lfg::RoleHealer)) == "healer");
    CHECK(lfg::CoreRoleBits(lfg::RoleTank) == lfg::CoreRoleTank);
    CHECK(lfg::CoreRoleBits(lfg::RoleHealer) == lfg::CoreRoleHealer);
    CHECK(lfg::CoreRoleBits(lfg::RoleDps) == lfg::CoreRoleDamage);
    CHECK(lfg::CoreRoleBits(lfg::RoleNone) == 0);
    CHECK(lfg::EngineRoleOfCore(lfg::CoreRoleLeader | lfg::CoreRoleTank) == lfg::RoleTank);
    CHECK(lfg::EngineRoleOfCore(lfg::CoreRoleLeader | lfg::CoreRoleHealer) == lfg::RoleHealer);
    CHECK(lfg::EngineRoleOfCore(lfg::CoreRoleLeader | lfg::CoreRoleDamage) == lfg::RoleDps);

    // ---- the party the core asks for ----
    CHECK(Slots(lfg::MissingSlots(lfg::RoleDps, {})) == "tank,healer,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleTank, {})) == "healer,dps,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleHealer, {})) == "tank,dps,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleDps, { lfg::RoleTank })) == "healer,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleDps, { lfg::RoleTank, lfg::RoleHealer })) == "dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleDps, { lfg::RoleTank, lfg::RoleHealer, lfg::RoleDps })) == "dps");
    CHECK(lfg::MissingSlots(lfg::RoleDps, { lfg::RoleTank, lfg::RoleHealer, lfg::RoleDps, lfg::RoleDps }).empty());
    // A second tank or healer claim does not eat a slot it does not have; the excess is ignored.
    CHECK(Slots(lfg::MissingSlots(lfg::RoleTank, { lfg::RoleTank, lfg::RoleTank })) == "healer,dps,dps,dps");

    // ---- the player's role and the other humans' roles take their slots ----
    CHECK(Slots(lfg::MissingSlots(lfg::RoleTank, { lfg::RoleHealer })) == "dps,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleHealer, { lfg::RoleTank })) == "dps,dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleDps, { lfg::RoleTank, lfg::RoleHealer })) == "dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleTank, { lfg::RoleHealer, lfg::RoleDps })) == "dps,dps");
    CHECK(Slots(lfg::MissingSlots(lfg::RoleHealer, { lfg::RoleTank, lfg::RoleDps })) == "dps,dps");

    // ---- role sources: LFG/listing role, party role, remembered solo SetRole, spec, then dps ----
    CHECK(lfg::ValidCoreRoleBits(lfg::CoreRoleLeader | lfg::CoreRoleTank | lfg::CoreRoleHealer | lfg::CoreRoleDamage));
    CHECK(lfg::ValidCoreRoleBits(0));
    CHECK(!lfg::ValidCoreRoleBits(0x10));
    {
        lfg::RoleSources none;
        CHECK(lfg::ResolveRole(none) == lfg::RoleDps);

        lfg::RoleSources spec;
        spec.spec = lfg::RoleHealer;
        CHECK(lfg::ResolveRole(spec) == lfg::RoleHealer);

        lfg::RoleSources solo;               // CMSG_SET_ROLE remembered while solo (group absent)
        solo.remembered = lfg::RoleTank;
        solo.spec = lfg::RoleDps;
        CHECK(lfg::ResolveRole(solo) == lfg::RoleTank);

        lfg::RoleSources party;              // party role icon (Group::GetLfgRoles)
        party.group = lfg::RoleHealer;
        party.spec = lfg::RoleDps;
        CHECK(lfg::ResolveRole(party) == lfg::RoleHealer);

        lfg::RoleSources lfgRole;            // role ticked in the Group Finder window / listing
        lfgRole.lfg = lfg::RoleTank;
        lfgRole.group = lfg::RoleHealer;
        lfgRole.remembered = lfg::RoleDps;
        lfgRole.spec = lfg::RoleDps;
        CHECK(lfg::ResolveRole(lfgRole) == lfg::RoleTank);
    }

    // ---- the role poll pick: forced, natural, no human tank/healer duplicate, class fallback ----
    {
        lfg::RolePollFacts facts;
        facts.classId = 11;                  // feral druid
        facts.naturalRoles = lfg::RoleTank;
        CHECK(lfg::PickRoleForPoll(facts) == lfg::RoleTank);
        facts.heldByHumans = lfg::RoleTank;
        CHECK(lfg::PickRoleForPoll(facts) == lfg::RoleDps);   // player tank -> feral druid dps

        facts.forcedRole = lfg::RoleTank;    // an explicit .tb role order wins
        CHECK(lfg::PickRoleForPoll(facts) == lfg::RoleTank);

        lfg::RolePollFacts priest;
        priest.classId = 5;                  // priest
        priest.naturalRoles = lfg::RoleHealer;
        priest.heldByHumans = lfg::RoleHealer;
        CHECK(lfg::PickRoleForPoll(priest) == lfg::RoleDps);

        lfg::RolePollFacts mage;
        mage.classId = 8;                    // mage
        mage.naturalRoles = lfg::RoleDps;
        mage.heldByHumans = lfg::RoleDps;
        CHECK(lfg::PickRoleForPoll(mage) == lfg::RoleDps);    // damage has three seats

        lfg::RolePollFacts naturalChoice;
        naturalChoice.classId = 1;           // warrior
        naturalChoice.naturalRoles = lfg::RoleTank | lfg::RoleDps;
        naturalChoice.heldByHumans = lfg::RoleTank;
        CHECK(lfg::PickRoleForPoll(naturalChoice) == lfg::RoleDps);

        lfg::RolePollFacts noNatural;
        noNatural.classId = 8;
        CHECK(lfg::PickRoleForPoll(noNatural) == lfg::RoleDps);
    }

    // ---- one refusal at a time, from an otherwise eligible tank ----
    {
        struct Case { char const* what; void (*spoil)(lfg::CandidateFacts&); lfg::Refusal expected; };
        Case const cases[] =
        {
            { "not in the world", [](lfg::CandidateFacts& f) { f.inWorld = false; }, lfg::Refusal::NotInWorld },
            { "not free", [](lfg::CandidateFacts& f) { f.free = false; }, lfg::Refusal::NotFree },
            { "has a master", [](lfg::CandidateFacts& f) { f.hasMaster = true; }, lfg::Refusal::NotFree },
            { "grouped", [](lfg::CandidateFacts& f) { f.grouped = true; }, lfg::Refusal::Grouped },
            { "no brain", [](lfg::CandidateFacts& f) { f.hasBrain = false; }, lfg::Refusal::NoBrain },
            { "in a battleground", [](lfg::CandidateFacts& f) { f.inBattleground = true; }, lfg::Refusal::InBattleground },
            { "in a battleground queue", [](lfg::CandidateFacts& f) { f.inBattlegroundQueue = true; }, lfg::Refusal::InBattleground },
            { "teleporting", [](lfg::CandidateFacts& f) { f.teleporting = true; }, lfg::Refusal::Teleporting },
            { "on a taxi", [](lfg::CandidateFacts& f) { f.flying = true; }, lfg::Refusal::Flying },
            { "in combat", [](lfg::CandidateFacts& f) { f.inCombat = true; }, lfg::Refusal::InCombat },
            { "dead", [](lfg::CandidateFacts& f) { f.alive = false; }, lfg::Refusal::Dead },
            { "level 9", [](lfg::CandidateFacts& f) { f.level = 9; }, lfg::Refusal::LowLevel },
            { "other team", [](lfg::CandidateFacts& f) { f.team = 67; }, lfg::Refusal::OtherTeam },
            { "claimed", [](lfg::CandidateFacts& f) { f.claimed = true; }, lfg::Refusal::Claimed },
            { "no tank spec", [](lfg::CandidateFacts& f) { f.naturalRoles = lfg::RoleDps; }, lfg::Refusal::WrongRole },
        };
        for (Case const& c : cases)
        {
            lfg::CandidateFacts facts = EligibleBot();
            c.spoil(facts);
            lfg::Refusal const got = lfg::CandidateRefusal(facts, lfg::RoleTank, 469, false);
            if (got != c.expected)
                std::printf("FAIL %s: got %s\n", c.what, lfg::RefusalName(got));
            ++g_checks;
            g_fail += got != c.expected;
        }
    }

    // ---- natural spec vs borrowing ----
    {
        lfg::CandidateFacts mage = EligibleBot();
        mage.classId = 8;
        mage.naturalRoles = lfg::RoleDps;
        CHECK(lfg::CandidateRefusal(mage, lfg::RoleDps, 469, false) == lfg::Refusal::None);
        CHECK(lfg::CandidateRefusal(mage, lfg::RoleTank, 469, false) == lfg::Refusal::WrongRole);
        CHECK(lfg::CandidateRefusal(mage, lfg::RoleTank, 469, true) == lfg::Refusal::NoKit);

        lfg::CandidateFacts warrior = EligibleBot();   // arms warrior: no tank spec, but the class has a tank kit
        warrior.naturalRoles = lfg::RoleDps;
        CHECK(lfg::CandidateRefusal(warrior, lfg::RoleTank, 469, false) == lfg::Refusal::WrongRole);
        CHECK(lfg::CandidateRefusal(warrior, lfg::RoleTank, 469, true) == lfg::Refusal::None);

        lfg::CandidateFacts priest = EligibleBot();
        priest.classId = 5;
        priest.naturalRoles = lfg::RoleHealer;
        CHECK(lfg::CandidateRefusal(priest, lfg::RoleHealer, 469, false) == lfg::Refusal::None);
        CHECK(lfg::ClassFillsRole(5, lfg::RoleHealer));
        CHECK(lfg::ClassFillsRole(7, lfg::RoleHealer));
        CHECK(!lfg::ClassFillsRole(8, lfg::RoleHealer));
        CHECK(!lfg::ClassFillsRole(5, lfg::RoleTank));
    }

    // ---- preference: natural over borrowed, then the level, then the order ----
    {
        std::vector<lfg::CandidateFacts> bots(3, EligibleBot());
        bots[0].naturalRoles = lfg::RoleDps;      // borrows the tank slot, closest level
        bots[0].level = 40;
        bots[1].naturalRoles = lfg::RoleTank;     // natural, far from the player
        bots[1].level = 60;
        bots[2].naturalRoles = lfg::RoleTank;     // natural, closest level and smaller index than 1's gap? 20 vs 1
        bots[2].level = 41;
        lfg::Choice const choice = lfg::PickCandidate(bots, lfg::RoleTank, 40, 469, true);
        CHECK(choice.index == 2);
        CHECK(!choice.borrowed);
        CHECK(lfg::PickCandidate(bots, lfg::RoleTank, 40, 469, false).index == 2);

        // Two natural candidates at the same gap: the lower index wins (the caller passes them by guid).
        std::vector<lfg::CandidateFacts> tied(2, EligibleBot());
        tied[0].level = 41;
        tied[1].level = 39;
        CHECK(lfg::PickCandidate(tied, lfg::RoleTank, 40, 469, false).index == 0);

        // No eligible candidate: -1.
        std::vector<lfg::CandidateFacts> none(1, EligibleBot());
        none[0].naturalRoles = lfg::RoleNone;
        CHECK(lfg::PickCandidate(none, lfg::RoleTank, 40, 469, false).index == -1);
        // Borrowing picks it and says so.
        lfg::Choice const borrowed = lfg::PickCandidate(none, lfg::RoleTank, 40, 469, true);
        CHECK(borrowed.index == 0);
        CHECK(borrowed.borrowed);
    }

    // ---- the carry-XP spread (Classic.DungeonCarryXpBlock): a member 13+ levels above the mobs gives the party no kill XP ----
    {
        CHECK(lfg::CarryXpSpreadOk(30, 18));     // 12 above: still inside the block
        CHECK(!lfg::CarryXpSpreadOk(31, 18));    // 13 above: refused
        CHECK(lfg::CarryXpSpreadOk(60, 0));      // mobs unknown: always fine
    }

    // ---- the cap keeps the party's kill XP: only a player past the dungeon's highest mobs has none left to keep ----
    {
        // A dungeon whose mobs are 18-26: level 31 outgrew the lowest mobs only, so the crew is still capped at 18.
        CHECK(lfg::EffectiveXpFloor(31, { { 18, 26 } }) == 18);
        CHECK(lfg::EffectiveXpFloor(38, { { 18, 26 } }) == 18);   // 12 above the highest mob: still inside
        CHECK(lfg::EffectiveXpFloor(40, { { 18, 26 } }) == 0);    // 13 above the highest: no kill XP anywhere
        CHECK(lfg::EffectiveXpFloor(60, { { 17, 26 } }) == 0);    // Deadmines at 60
        CHECK(lfg::EffectiveXpFloor(60, {}) == 0);                // nothing advertised: no cap
        CHECK(lfg::EffectiveXpFloor(30, { { 0, 0 }, { 18, 26 } }) == 18);   // an unknown band adds no cap
        CHECK(lfg::EffectiveXpFloor(25, { { 18, 26 }, { 24, 34 } }) == 18); // the lowest floor among both
        CHECK(lfg::EffectiveXpFloor(39, { { 18, 26 }, { 24, 34 } }) == 24); // the first is outgrown, the second is not
        CHECK(lfg::EffectiveXpFloor(47, { { 18, 26 }, { 24, 34 } }) == 0);  // both outgrown: any level
        // One dungeon's band, the manual fill's form.
        CHECK(lfg::EffectiveXpFloor(31, 18, 26) == 18);
        CHECK(lfg::EffectiveXpFloor(40, 18, 26) == 0);
        CHECK(lfg::EffectiveXpFloor(60, 0, 0) == 0);              // mobs unknown: no cap

        // #1257: Ragefire Chasm's real mobs are 13-16 (not the client's recommended 13-18): a level-29 player has
        // outgrown every mob there (13 above the top), so the fill drops its cap and may take a level 30 bot.
        CHECK(lfg::EffectiveXpFloor(29, { { 13, 18 } }) == 13);   // the old recommended band still capped a level 29 player
        CHECK(lfg::EffectiveXpFloor(29, { { 13, 16 } }) == 0);
        std::vector<lfg::CandidateFacts> rfc(1, EligibleBot());
        rfc[0].level = 30;
        CHECK(lfg::PickCandidate(rfc, lfg::RoleTank, 29, 469, false,
                  lfg::EffectiveXpFloor(29, { { 13, 16 } })).index == 0);
        CHECK(lfg::PickCandidate(rfc, lfg::RoleTank, 29, 469, false,
                  lfg::EffectiveXpFloor(29, { { 13, 18 } })).index == -1);

        // #1079: the cap holds the whole party's kill XP, so the lowest real member judges it: a leader past the mobs
        // does not switch it off for a friend below them, while a solo player past the highest mobs still has none.
        CHECK(lfg::LowestLevel(40, { 20 }) == 20);                // the friend lowers the leader's level
        CHECK(lfg::EffectiveXpFloor(lfg::LowestLevel(40, { 20 }), { { 18, 26 } }) == 18);
        CHECK(lfg::LowestLevel(40, {}) == 40);                    // solo: the listing player's own level
        CHECK(lfg::EffectiveXpFloor(lfg::LowestLevel(40, {}), { { 18, 26 } }) == 0);
        CHECK(lfg::EffectiveXpFloor(lfg::LowestLevel(60, {}), { { 17, 26 } }) == 0);   // Deadmines solo at 60
        CHECK(lfg::LowestLevel(20, { 0, 45 }) == 20);             // an unknown level is no floor

        std::vector<lfg::CandidateFacts> bots(2, EligibleBot());
        bots[0].level = 31;                      // natural tank, 13 above the lowest mobs but inside the highest
        bots[1].level = 25;                      // natural tank, inside the block
        CHECK(lfg::PickCandidate(bots, lfg::RoleTank, 31, 469, false,
                  lfg::EffectiveXpFloor(31, { { 18, 26 } })).index == 1);
        // A player past every mob of the dungeon gives the party no kill XP whatever the bots are: any level may fill.
        std::vector<lfg::CandidateFacts> far(1, EligibleBot());
        far[0].level = 60;
        CHECK(lfg::PickCandidate(far, lfg::RoleTank, 40, 469, false,
                  lfg::EffectiveXpFloor(40, { { 18, 26 } })).index == 0);
        CHECK(lfg::PickCandidate(far, lfg::RoleTank, 31, 469, false,
                  lfg::EffectiveXpFloor(31, { { 18, 26 } })).index == -1);
        CHECK(lfg::PickCandidate(bots, lfg::RoleTank, 31, 469, false, 0).index == 0);   // no cap at all

        // A re-post whose cap drops lets go of the fill's own bots above it.
        std::uint32_t const cap = 13;            // Ragefire Chasm's floor
        CHECK(lfg::ClaimAboveCap(29, false, false, cap));    // a fill bot 16 above the mobs goes
        CHECK(!lfg::ClaimAboveCap(25, false, false, cap));   // 12 above: still inside the block
        CHECK(!lfg::ClaimAboveCap(29, true, false, cap));    // the player's own bot is never touched
        CHECK(!lfg::ClaimAboveCap(29, false, true, cap));    // already in the instance: the run finishes
        CHECK(!lfg::ClaimAboveCap(60, false, false, 0));     // no cap to keep: nobody goes
        // A claim over the cap is pending while its bot is still inside the instance: the run has to be remembered so
        // the release waits for it to end instead of firing when the party steps out to repair or revive outside.
        CHECK(lfg::ClaimOverCap(29, false, cap));
        CHECK(!lfg::ClaimOverCap(25, false, cap));           // 12 above: still inside the block
        CHECK(!lfg::ClaimOverCap(29, true, cap));            // the player's own bot is never touched
        CHECK(!lfg::ClaimOverCap(60, false, 0));             // no cap to keep: nothing pending
        CHECK(lfg::ClaimAboveCap(29, false, false, cap) == lfg::ClaimOverCap(29, false, cap));
    }

    // ---- a dungeon's mob band: only XP-awarding creatures, spawn classic levels before template levels (#1265) ----
    {
        // The core's own exclusions (Creature::InitEntry): civilians, triggers, critters and NO_XP creatures give no kill XP.
        CHECK(lfg::MobGivesKillXp(false, false, false, false, false));
        CHECK(!lfg::MobGivesKillXp(true, false, false, false, false));   // civilian
        CHECK(!lfg::MobGivesKillXp(false, true, false, false, false));   // trigger
        CHECK(!lfg::MobGivesKillXp(false, false, true, false, false));   // critter (level-1 snakes, Frail Skeletons)
        CHECK(!lfg::MobGivesKillXp(false, false, false, true, false));   // CREATURE_FLAG_EXTRA_NO_XP
        // A zero experience modifier (ModExperience, Formulas.h XP::Gain) awards no kill XP: Sunken Temple's Oozeling
        // 8257 (level 40) must not lower the dungeon's band.
        CHECK(!lfg::MobGivesKillXp(false, false, false, false, true));

        // A spawn-specific classic level wins over the template's (Creature::ApplyLevelScaling): RFD's Skeletal Servants.
        lfg::XpBand const spawnWins = lfg::MobLevelBand(true, 33, 34, true, 57, 58);
        CHECK(spawnWins.floor == 33 && spawnWins.ceiling == 34);
        lfg::XpBand const entryFallback = lfg::MobLevelBand(false, 0, 0, true, 57, 58);
        CHECK(entryFallback.floor == 57 && entryFallback.ceiling == 58);
        lfg::XpBand const none = lfg::MobLevelBand(false, 0, 0, false, 0, 0);
        CHECK(none.floor == 0 && none.ceiling == 0);
        lfg::XpBand const emptySpawn = lfg::MobLevelBand(true, 0, 0, true, 18, 26);
        CHECK(emptySpawn.floor == 18 && emptySpawn.ceiling == 26);   // an empty spawn band falls back

        // A dungeon's band accumulates every covering creature band; an encounter-only boss raises its ceiling.
        lfg::XpBand merged;
        lfg::MergeXpBand(merged, lfg::MobLevelBand(false, 0, 0, false, 0, 0));
        CHECK(merged.floor == 0 && merged.ceiling == 0);
        lfg::MergeXpBand(merged, lfg::MobLevelBand(false, 0, 0, true, 18, 21));
        CHECK(merged.floor == 18 && merged.ceiling == 21);
        lfg::MergeXpBand(merged, lfg::MobLevelBand(false, 0, 0, true, 22, 22));
        CHECK(merged.floor == 18 && merged.ceiling == 22);   // Mutanus (22) raises Wailing Caverns' static 18-21
        lfg::MergeXpBand(merged, lfg::MobLevelBand(false, 0, 0, true, 17, 20));
        CHECK(merged.floor == 17 && merged.ceiling == 22);
        CHECK(lfg::EffectiveXpFloor(34, 18, 21) == 0);       // static ceiling alone drops the cap at 34
        CHECK(lfg::EffectiveXpFloor(34, merged.floor, 22) == 17);   // with Mutanus it waits until 35

        // Encounter-script bosses with no static spawn carry their map and entry, so the band scan can join their
        // classic level: Wailing Caverns' Mutanus 3654 is above the static mobs' 21.
        bool mutanus = false;
        for (lfg::EncounterMob const& mob : lfg::kEncounterOnlyMobs)
        {
            CHECK(mob.mapId != 0 && mob.entry != 0);
            if (mob.mapId == 43 && mob.entry == 3654)
                mutanus = true;
        }
        CHECK(mutanus);
        CHECK(lfg::IsEncounterOnlyMob(43, 3654));
        CHECK(!lfg::IsEncounterOnlyMob(43, 3669));
        // Zul'Farrak's pyramid event summons these with no static spawn: lower-level enemies that lower the floor.
        CHECK(lfg::IsEncounterOnlyMob(209, 8138));   // Sul'lithuz Broodling, level 39
        CHECK(lfg::IsEncounterOnlyMob(209, 8876));   // Sandfury Acolyte, levels 42-44
    }

    // ---- the over-cap release deferral: a real player's corpse alone never holds the fill's bots ----
    {
        // Inside, on its way in, or off the map: any member defers the release.
        CHECK(lfg::MemberDefersCapRelease(false, true, false, false, false, false));
        CHECK(lfg::MemberDefersCapRelease(false, false, false, false, true, false));
        CHECK(lfg::MemberDefersCapRelease(false, false, false, false, false, true));
        // A bot dead or a bot's corpse in an instance: a wipe's run is not over.
        CHECK(lfg::MemberDefersCapRelease(true, false, true, false, false, false));
        CHECK(lfg::MemberDefersCapRelease(true, false, false, true, false, false));
        // A real player dead or a real player's corpse in an instance, outside and on a readable map: no deferral.
        CHECK(!lfg::MemberDefersCapRelease(false, false, true, false, false, false));
        CHECK(!lfg::MemberDefersCapRelease(false, false, false, true, false, false));
        // A living member outside an instance defers nothing.
        CHECK(!lfg::MemberDefersCapRelease(true, false, false, false, false, false));
        CHECK(!lfg::MemberDefersCapRelease(false, false, false, false, false, false));
    }

    // ---- a deferred run stays deferred while its instance is loaded or the party still resolves to it (#1265) ----
    {
        CHECK(lfg::StoredInstanceStillRunning(true, true, false));     // the map is still loaded
        CHECK(lfg::StoredInstanceStillRunning(true, false, true));     // unloaded, but the party still resolves to it
        CHECK(!lfg::StoredInstanceStillRunning(true, false, false));   // reset or replaced: release
        CHECK(!lfg::StoredInstanceStillRunning(false, true, true));    // no stored run: nothing to defer
        CHECK(!lfg::StoredInstanceStillRunning(false, false, false));
    }

    // ---- a stored instance follows only a pending over-cap release and is forgotten once nothing is pending (#1265) ----
    {
        // No over-cap claim (none, cap 0, all within cap): nothing is remembered and an old instance is cleared.
        lfg::CapReleasePlan const quiet = lfg::PlanCapRelease(false, true, true, false, true);
        CHECK(quiet.clear && !quiet.remember);
        lfg::CapReleasePlan const empty = lfg::PlanCapRelease(false, false, false, false, false);
        CHECK(!empty.clear && !empty.remember && !empty.defer);
        // A pending release deferred by the party standing inside its instance remembers that run.
        lfg::CapReleasePlan const inside = lfg::PlanCapRelease(true, true, false, false, false);
        CHECK(inside.remember && inside.defer && !inside.clear);
        lfg::CapReleasePlan const insideOld = lfg::PlanCapRelease(true, true, true, false, false);
        CHECK(insideOld.remember && insideOld.defer && !insideOld.clear);
        // Outside again: the stored run keeps the release deferred while it is loaded or still the party's instance.
        lfg::CapReleasePlan const outRunning = lfg::PlanCapRelease(true, false, true, true, false);
        CHECK(outRunning.defer && !outRunning.clear && !outRunning.remember);
        // Its instance reset or was replaced: forget it and let the release run.
        lfg::CapReleasePlan const outGone = lfg::PlanCapRelease(true, false, true, false, false);
        CHECK(!outGone.defer && outGone.clear && !outGone.remember);
        // A member still in transit holds the pass without judging the stored run.
        lfg::CapReleasePlan const transit = lfg::PlanCapRelease(true, false, true, false, true);
        CHECK(transit.defer && !transit.clear && !transit.remember);
        // No stored run and nobody inside: a pending claim is released unless a member defers it.
        lfg::CapReleasePlan const out = lfg::PlanCapRelease(true, false, false, false, false);
        CHECK(!out.defer && !out.clear && !out.remember);
        lfg::CapReleasePlan const memberDefer = lfg::PlanCapRelease(true, false, false, false, true);
        CHECK(memberDefer.defer && !memberDefer.clear && !memberDefer.remember);
    }

    // ---- the over-cap release deferral: a real player's corpse alone never holds the fill's bots ----
    {
        // Inside, on its way in, or off the map: any member defers the release.
        CHECK(lfg::MemberDefersCapRelease(false, true, false, false, false, false));
        CHECK(lfg::MemberDefersCapRelease(false, false, false, false, true, false));
        CHECK(lfg::MemberDefersCapRelease(false, false, false, false, false, true));
        // A bot dead or a bot's corpse in an instance: a wipe's run is not over.
        CHECK(lfg::MemberDefersCapRelease(true, false, true, false, false, false));
        CHECK(lfg::MemberDefersCapRelease(true, false, false, true, false, false));
        // A real player dead or a real player's corpse in an instance, outside and on a readable map: no deferral.
        CHECK(!lfg::MemberDefersCapRelease(false, false, true, false, false, false));
        CHECK(!lfg::MemberDefersCapRelease(false, false, false, true, false, false));
        // A living member outside an instance defers nothing.
        CHECK(!lfg::MemberDefersCapRelease(true, false, false, false, false, false));
        CHECK(!lfg::MemberDefersCapRelease(false, false, false, false, false, false));
    }

    // ---- a deferred run stays deferred while its instance still exists (outside revive, repair trip) ----
    {
        CHECK(lfg::StoredInstanceStillRunning(true, true));
        CHECK(!lfg::StoredInstanceStillRunning(true, false));    // the run's instance is gone: release
        CHECK(!lfg::StoredInstanceStillRunning(false, true));    // no stored run: nothing to defer
        CHECK(!lfg::StoredInstanceStillRunning(false, false));
    }

    // ---- release and completion ----
    {
        lfg::PlayerFacts player;
        player.online = true;
        player.inWorld = true;
        player.inGroup = true;
        CHECK(!lfg::ShouldRelease(player));
        player.inGroup = false;
        CHECK(!lfg::ShouldRelease(player));   // queued solo, no bot yet
        player.hasClaims = true;
        CHECK(lfg::ShouldRelease(player));    // the party a bot joined is gone
        player.inGroup = true;
        player.online = false;
        CHECK(lfg::ShouldRelease(player));
        player.online = true;
        player.inWorld = false;
        CHECK(lfg::ShouldRelease(player));
        CHECK(!lfg::PartyComplete(4));
        CHECK(lfg::PartyComplete(5));
    }


    // ---- a player's own bot may fill a slot without becoming free ----
    {
        lfg::CandidateFacts own = EligibleBot();
        own.free = false;
        own.hasMaster = true;
        own.owned = true;
        CHECK(lfg::CandidateRefusal(own, lfg::RoleTank, 469, false) == lfg::Refusal::None);
        own.owned = false;
        CHECK(lfg::CandidateRefusal(own, lfg::RoleTank, 469, false) == lfg::Refusal::NotFree);
    }

    if (g_fail)
    {
        std::printf("%d of %d checks FAILED\n", g_fail, g_checks);
        return 1;
    }
    std::printf("test_lfg_fill_policy: %d checks OK\n", g_checks);
    return 0;
}
