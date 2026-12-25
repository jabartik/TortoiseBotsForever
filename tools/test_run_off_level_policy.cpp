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

    // The deck of a lift under its feet: standing on a moving object is not being under the floor.
    offlevel::Facts deck = fell;
    deck.onDeck = true;
    CHECK(!offlevel::Off(deck, std::vector<float>(4, 80.0f)));
    CHECK(offlevel::OnDeck(0.0f, 0.0f, 0.0f));
    CHECK(offlevel::OnDeck(6.0f, 6.0f, -2.0f)); // the far corner of a deck
    CHECK(!offlevel::OnDeck(9.0f, 9.0f, 0.0f));  // beside the shaft
    CHECK(!offlevel::OnDeck(0.0f, 0.0f, 12.0f)); // the lift is away above
    CHECK(!offlevel::OnDeck(0.0f, 0.0f, -12.0f));

    // One member ticked once a second, as the run does it; true when he was brought at any tick of [from, to].
    std::vector<float> const party(4, 80.0f);
    auto const ticks = [&party](offlevel::Watch& w, offlevel::Facts f, float z, float zStep, std::uint32_t from, std::uint32_t to) {
        bool brought = false;
        for (std::uint32_t t = from; t <= to; t += 1000, z += zStep)
        {
            f.z = z;
            brought = offlevel::Due(w, offlevel::Off(f, party), z, t, 7) || brought;
        }
        return brought;
    };

    // He stands 5 s at one height with no way, then the 3 s clock runs: not before 8 s, at 8 s. A true fall is still rescued.
    offlevel::Watch w;
    CHECK(!ticks(w, fell, 59.7f, 0.0f, 1000, 8000));
    CHECK(ticks(w, fell, 59.7f, 0.0f, 9000, 9000));

    // A lift between two floors: it goes up and down with the platform, however long the ride lasts.
    offlevel::Watch riding;
    CHECK(!ticks(riding, fell, 30.0f, 2.0f, 1000, 16000));
    CHECK(!ticks(riding, fell, 60.0f, -2.0f, 17000, 30000));

    // In the shaft while the lift is away: no deck under him. Hanging still with no way he is judged like any fallen member.
    offlevel::Watch shaft;
    CHECK(!ticks(shaft, fell, 40.0f, 0.0f, 1000, 8000));
    CHECK(ticks(shaft, fell, 40.0f, 0.0f, 9000, 9000));

    // In water under a bridge: never while he swims, and the 5 s start over once he is out.
    offlevel::Watch swim;
    offlevel::Facts water = fell;
    water.afloat = true;
    CHECK(!ticks(swim, water, 59.7f, 0.0f, 1000, 20000));
    CHECK(!ticks(swim, fell, 59.7f, 0.0f, 21000, 28000));
    CHECK(ticks(swim, fell, 59.7f, 0.0f, 29000, 29000));

    // In the middle of a jump or a fall (no falling flag): never while his height changes, 8 s after he landed.
    offlevel::Watch falling;
    CHECK(!ticks(falling, fell, 66.0f, -1.5f, 1000, 5000)); // 66 down to 60
    CHECK(!ticks(falling, fell, 60.0f, 0.0f, 6000, 12000));
    CHECK(ticks(falling, fell, 60.0f, 0.0f, 13000, 13000));

    // On a lower floor with an upper floor above him: with a way (stairs) never; small height steps still count as standing.
    offlevel::Watch lower;
    offlevel::Facts stairs = fell;
    stairs.noWayToLead = false;
    CHECK(!ticks(lower, stairs, 59.7f, 0.0f, 1000, 30000));
    CHECK(!ticks(lower, fell, 59.7f, 0.0f, 31000, 32000));
    CHECK(!ticks(lower, fell, 60.2f, 0.0f, 33000, 38000));
    CHECK(ticks(lower, fell, 59.9f, 0.0f, 39000, 39000));

    // Ticks the run did not make (a pause, a fight of the lead, a player): nobody saw him stand, so the 5 s start over.
    offlevel::Watch gap;
    CHECK(!ticks(gap, fell, 59.7f, 0.0f, 1000, 6000));
    CHECK(!ticks(gap, fell, 59.7f, 0.0f, 60000, 67000));
    CHECK(ticks(gap, fell, 59.7f, 0.0f, 68000, 68000));

    // Twice a row, 10 s apart; a new row starts the 3 s over, not the standing.
    offlevel::Watch capped;
    auto const at = [&capped, &fell](std::uint32_t t, std::size_t step) { return offlevel::Due(capped, true, fell.z, t, step); };
    std::vector<std::uint32_t> sent;
    for (std::uint32_t t = 1000; t <= 60000; t += 1000)
        if (at(t, 7))
            sent.push_back(t);
    CHECK((sent == std::vector<std::uint32_t>{ 9000, 19000 }));
    sent.clear();
    for (std::uint32_t t = 61000; t <= 70000; t += 1000)
        if (at(t, 8))
            sent.push_back(t);
    CHECK((sent == std::vector<std::uint32_t>{ 64000 }));
    return 0;
}
