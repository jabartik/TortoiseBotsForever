// The store of the run's own raid icons (forever/src/host/TbRunMarkPure.h), the one TbHostBossPlanFight.cpp keeps.
#include "host/TbRunMarkPure.h"

#include <cstdio>
#include <map>

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace plan = TortoiseBots::bossplan;

int main()
{
    constexpr int kSkull = 7, kImmune = 100, kOther = 200;
    std::map<int, int> icons;
    std::vector<int> run;
    auto wears = [&](int unit) { for (auto const& icon : icons) if (icon.second == unit) return true; return false; };
    // The core's own rule: one icon a unit, one unit an icon.
    auto set = [&](int icon, int unit)
    {
        for (auto& other : icons) if (unit && other.second == unit) other.second = 0;
        icons[icon] = unit;
    };
    auto player = [&](int icon, int unit)    // his client's packet, seen before the core acts on it
    {
        plan::ForgetMarksSetByPlayer(run, unit, icons[icon]);
        set(icon, unit);
    };

    // The run skulls the mob; the player moves the skull away and later puts it back: it is his mark now.
    plan::NoteRunMark(run, int(kImmune), true, wears);
    set(kSkull, kImmune);
    CHECK(plan::IsRunMarked(run, int(kImmune), wears));
    player(kSkull, kOther);
    player(kSkull, kImmune);
    CHECK(!plan::IsRunMarked(run, int(kImmune), wears));
    // ... and the run's later order on it leaves it his.
    plan::NoteRunMark(run, int(kImmune), true, wears);
    CHECK(!plan::IsRunMarked(run, int(kImmune), wears));

    // He sets the skull again on the mob that wears the run's skull: his.
    icons.clear();
    run.clear();
    plan::NoteRunMark(run, int(kImmune), true, wears);
    set(kSkull, kImmune);
    player(kSkull, kImmune);
    CHECK(!plan::IsRunMarked(run, int(kImmune), wears));

    // The run's own mark stays the run's while nobody touches it; another icon of the player's on another unit changes nothing.
    icons.clear();
    run.clear();
    plan::NoteRunMark(run, int(kImmune), true, wears);
    set(kSkull, kImmune);
    player(0, kOther);
    CHECK(plan::IsRunMarked(run, int(kImmune), wears));

    // Where the player's own skull is: set, moved, taken off, or lost to another icon of his on that unit.
    int his = 0;
    plan::NotePlayerSkull(his, kSkull, int(kImmune));
    CHECK(his == kImmune);
    plan::NotePlayerSkull(his, 0, int(kOther));
    CHECK(his == kImmune);
    plan::NotePlayerSkull(his, kSkull, int(kOther));
    CHECK(his == kOther);
    plan::NotePlayerSkull(his, kSkull, 0);
    CHECK(his == 0);
    plan::NotePlayerSkull(his, kSkull, int(kImmune));
    plan::NotePlayerSkull(his, 4, int(kImmune));
    CHECK(his == 0);

    // A stored skull is gone once its unit dies, despawns or leaves the party's map, or wears another icon.
    CHECK(!plan::PlayerSkullGone(true, true, true, true));
    CHECK(plan::PlayerSkullGone(false, true, true, true));
    CHECK(plan::PlayerSkullGone(true, false, true, true));
    CHECK(plan::PlayerSkullGone(true, true, false, true));
    CHECK(plan::PlayerSkullGone(true, true, true, false));

    std::printf("%s checks=%d failures=%d\n", g_fail ? "RESULT: FAIL" : "RESULT: PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
