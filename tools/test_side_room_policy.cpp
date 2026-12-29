#include "../ai/playerbot/policy/combat/SideRoomPolicy.h"
#include "../ai/playerbot/WandPolicy.h"
#include "../forever/src/host/TbDungeonReleaseWaitPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

namespace
{
struct XPlaneDoor
{
    float x = 0.0f, z0 = 0.0f, z1 = 0.0f;
    bool operator()(SideRoomXYZ const& a, SideRoomXYZ const& b) const
    {
        if ((a.x - x) * (b.x - x) > 0.0f || a.x == b.x)
            return false;
        float const t = (x - a.x) / (b.x - a.x);
        if (t < 0.0f || t > 1.0f)
            return false;
        float const z = a.z + (b.z - a.z) * t;
        return z >= z0 && z <= z1;
    }
};

struct YPlaneDoor
{
    float y = 0.0f, z0 = 0.0f, z1 = 0.0f;
    bool operator()(SideRoomXYZ const& a, SideRoomXYZ const& b) const
    {
        if ((a.y - y) * (b.y - y) > 0.0f || a.y == b.y)
            return false;
        float const t = (y - a.y) / (b.y - a.y);
        if (t < 0.0f || t > 1.0f)
            return false;
        float const z = a.z + (b.z - a.z) * t;
        return z >= z0 && z <= z1;
    }
};
}

int main()
{
    std::cout << "Starting TortoiseBots side-room policy tests...\n";

    // The five conditions of the scope: every one is needed.
    {
        SideRoomScope s;
        s.key = true;
        s.nonRaidDungeon = true;
        s.botLedRun = true;
        s.allBots = true;
        s.bossFights = true;
        CHECK(SideRoomOn(s));
        SideRoomScope t = s;
        t.key = false; CHECK(!SideRoomOn(t));
        t = s; t.nonRaidDungeon = false; CHECK(!SideRoomOn(t));
        t = s; t.botLedRun = false; CHECK(!SideRoomOn(t));
        t = s; t.allBots = false; CHECK(!SideRoomOn(t));
        t = s; t.bossFights = false; CHECK(!SideRoomOn(t));
    }

    // A door plane x = 159.7 at z 75-81; both points are lifted one yard in z before the crossing test.
    {
        XPlaneDoor const door{159.7f, 75.0f, 81.0f};
        std::vector<SideRoomXYZ> const through{{103, -2, 75}, {144, -2, 75}, {162, -3, 76}};
        CHECK(SideRoomRouteCrosses(through, door));
        std::vector<SideRoomXYZ> const shortWay{{103, -2, 75}, {144, -2, 75}, {150, -2, 75}};
        CHECK(!SideRoomRouteCrosses(shortWay, door));
        std::vector<SideRoomXYZ> const overDoor{{103, -2, 89}, {144, -2, 89}, {162, -3, 89}};
        CHECK(!SideRoomRouteCrosses(overDoor, door));
        CHECK(!SideRoomRouteCrosses({}, door));
        CHECK(!SideRoomRouteCrosses({SideRoomXYZ{144, -2, 75}}, door));
    }

    // Barov's room: the party fights at 180,-26 (behind the gate plane y = -21.3); a member at 179,-91 is on the same side.
    {
        YPlaneDoor const door{-21.3f, 72.0f, 81.0f};
        SideRoomXYZ const boss{180, -26, 76};
        std::vector<SideRoomXYZ> const inside{{179, -91, 72}, boss};
        CHECK(!SideRoomRouteCrosses(inside, door));
        std::vector<SideRoomXYZ> const outside{{182, -5, 76}, boss};
        CHECK(SideRoomRouteCrosses(outside, door));
    }

    // Which units a member may pick: cut off or a room add only what it sees, unless the unit is hitting it.
    {
        CHECK(!SideRoomTargetAllowed(true, true, false, false, false));   // cut off, unseen Gandling
        CHECK(SideRoomTargetAllowed(true, true, true, true, false));      // cut off, seen guardian
        CHECK(!SideRoomTargetAllowed(true, false, true, false, false));   // free, unseen guardian
        CHECK(SideRoomTargetAllowed(true, false, true, false, true));     // free, guardian that hits me
        CHECK(SideRoomTargetAllowed(true, false, false, false, false));   // free, unseen Gandling
        CHECK(SideRoomTargetAllowed(true, true, true, false, true));      // cut-off tank, guardian on him
        CHECK(!SideRoomTargetAllowed(true, true, true, false, false));    // cut-off tank, unseen guardian not hitting
        CHECK(SideRoomTargetAllowed(false, true, true, false, false));    // key off: all allowed
        CHECK(SideRoomTargetAllowed(false, true, false, false, false));
    }

    // The tank ignores a tank_ignore unit at any distance only with the key on.
    {
        CHECK(SideRoomTankIgnoreInRange(true, 46.0f, 40.0f));
        CHECK(!SideRoomTankIgnoreInRange(false, 46.0f, 40.0f));
        CHECK(SideRoomTankIgnoreInRange(false, 39.0f, 40.0f));
    }

    // A trapped bot sees two idle guardians 24 yards away, even when the leader is also inside.
    {
        SideRoomXYZ const healer{251, 1, 73}, tank{251, 2, 73}, leader{248, 1, 73};
        std::vector<SideRoomXYZ> const guardians{{227, 1, 73}, {227, 2, 73}};
        XPlaneDoor const door{220, 72, 77};
        for (SideRoomXYZ const& bot : {healer, tank})
        {
            CHECK(!SideRoomRouteCrosses({bot, leader}, door));
            bool const shut = SideRoomRouteCrosses({bot, kSideRoomChamber}, door);
            bool const cutOffWithDoorOpen =
                SideRoomRouteCrosses({bot, kSideRoomChamber}, [](auto const&, auto const&) { return false; });
            CHECK(shut && !cutOffWithDoorOpen);
            std::size_t picks = 0, picksAfterGuardiansDie = 0;
            for (SideRoomXYZ const& guardian : guardians)
            {
                bool const seen = !SideRoomRouteCrosses({bot, guardian}, door);
                CHECK(guardian.x + 24.0f == bot.x);
                picks += SideRoomPlayerGuardianAllowed(true, shut, true, seen);
                CHECK(!SideRoomPlayerGuardianAllowed(true, cutOffWithDoorOpen, true, seen));
                picksAfterGuardiansDie += SideRoomPlayerGuardianAllowed(true, shut, false, seen);
            }
            CHECK(picks == 2);
            CHECK(picksAfterGuardiansDie == 0);
            CHECK(!SideRoomPlayerGuardianAllowed(true, shut, true, false));
            CHECK(!SideRoomPlayerGuardianAllowed(false, shut, true, true));
        }

        HealerWandGate wand;
        wand.groupedHealer = true;
        wand.aloneNear = false;
        wand.noMana = WandLowMana(true, 0, true, 15, 15);
        CHECK(WandShouldStartShoot(wand.noMana, true, false));
        bool const seen = !SideRoomRouteCrosses({healer, guardians.front()}, door);
        bool const shut = SideRoomRouteCrosses({healer, kSideRoomChamber}, door);

        // The player released outside with one idle guardian left and the gate still shut.
        tbhost::dungeonwait::Wait wait;
        wait.Start({289, 1});
        CHECK(SideRoomPlayerGuardianAllowed(wait.HoldsLivingBot(true, 289, 1), shut, true, seen));
        CHECK(!SideRoomPlayerGuardianAllowed(wait.HoldsLivingBot(true, 289, 2), shut, true, seen));

        wand.targetEngaged = SideRoomPlayerGuardianAllowed(true, shut, true, seen);
        CHECK(HealerMayWand(wand));
        wand.noMana = false;
        wand.memberNeedsHeal = true;
        CHECK(!HealerMayWand(wand));
        wand.noMana = true;
        wand.memberNeedsHeal = false;
        bool const cutOffWithDoorOpen =
            SideRoomRouteCrosses({healer, kSideRoomChamber}, [](auto const&, auto const&) { return false; });
        wand.targetEngaged = SideRoomPlayerGuardianAllowed(true, cutOffWithDoorOpen, true, seen);
        CHECK(!HealerMayWand(wand));
    }

    std::cout << "RESULT: PASS\n";
    return 0;
}
