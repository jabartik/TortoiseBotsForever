// A dungeon run's member on another floor than its party (forever/src/host/run/TbRunOffLevelPure.h).
#include "../forever/src/host/run/TbRunOffLevelPure.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { if (!(x)) { std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; std::exit(1); } } while (0)

namespace offlevel = TortoiseBots::run::offlevel;

int main()
{
    // Lower Blackrock Spire step 507: the party at 80, the healer at 59.7 with no way to the lead bot.
    offlevel::Facts fell;
    fell.noWayToLead = true;
    fell.z = 59.7f;
    fell.leadZ = 80.0f;
    for (int size : { 5, 40 })
    {
        std::vector<float> others(size - 1, 80.0f); // the lead bot and the rest
        CHECK(offlevel::Off(fell, others));
        offlevel::Facts above = fell;
        above.z = 93.0f;
        CHECK(offlevel::Off(above, others));
        offlevel::Facts near = fell;
        near.z = 68.0f; // 12 yd: not far enough
        CHECK(!offlevel::Off(near, others));
        offlevel::Facts changed = fell;
        changed.onPurpose = true;
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.exempt = true;
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.noWayToLead = false; // stairs or a ramp: it walks
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.afloat = true; // on the lift itself
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.waitTransport = true; // waiting at the shaft for the lift
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.liftRow = true; // the run's present or next row uses a lift
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.reachable = true; // somebody is fighting it down there: no teleport out of a fight it is in
        CHECK(!offlevel::Off(changed, others));
        changed = fell;
        changed.leadAfloat = true; // Blackfathom Deeps: the lead bot dives, the last bot ashore reads no path
        CHECK(!offlevel::Off(changed, others));
    }
    // A bot really under the floor, no lift in sight: still brought back.
    CHECK(offlevel::Off(fell, std::vector<float>(4, 80.0f)));
    // Five: anybody else down there keeps it (the party is split, not one member lost).
    CHECK(!offlevel::Off(fell, { 80.0f, 80.0f, 80.0f, 60.0f }));
    // Forty: nine of the other 39 fallen beside it are still lost members, ten are a floor of their own.
    std::vector<float> raid(39, 80.0f);
    for (int i = 0; i < 9; ++i)
        raid[i] = 60.0f;
    CHECK(offlevel::Off(fell, raid));
    raid[9] = 60.0f;
    CHECK(!offlevel::Off(fell, raid));

    offlevel::Watch w;
    CHECK(!offlevel::Due(w, true, 1000, 7));
    CHECK(!offlevel::Due(w, true, 3999, 7));
    CHECK(offlevel::Due(w, true, 4000, 7));   // 3 s
    CHECK(!offlevel::Due(w, true, 8000, 7));
    CHECK(!offlevel::Due(w, true, 13999, 7)); // 10 s apart
    CHECK(offlevel::Due(w, true, 14000, 7));
    CHECK(!offlevel::Due(w, true, 60000, 7)); // twice a row
    CHECK(!offlevel::Due(w, true, 61000, 8)); // a new row starts over, 3 s again
    CHECK(offlevel::Due(w, true, 64000, 8));
    offlevel::Watch again;
    CHECK(!offlevel::Due(again, true, 1000, 7));
    CHECK(!offlevel::Due(again, false, 2000, 7)); // back on its floor: the clock starts over
    CHECK(!offlevel::Due(again, true, 4500, 7));
    CHECK(offlevel::Due(again, true, 7500, 7));
    return 0;
}
