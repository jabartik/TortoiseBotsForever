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
            brought = offlevel::Due(w, offlevel::Off(f, party), z, t, 7, f.falling) || brought;
        }
        return brought;
    };

    // No way and 12 yd off: brought after 3 s, on a real floor underfoot too (Lower Blackrock Spire step 507).
    offlevel::Watch w;
    CHECK(!ticks(w, fell, 59.7f, 0.0f, 1000, 3000));
    CHECK(ticks(w, fell, 59.7f, 0.0f, 4000, 4000));

    // He paces on uneven ground under the floor, up and down: the clock runs on.
    offlevel::Watch pacing;
    float const heights[] = { 59.7f, 61.9f, 59.4f, 62.0f };
    for (std::uint32_t i = 0; i < 4; ++i)
    {
        bool const brought = ticks(pacing, fell, heights[i], 0.0f, 1000 + i * 1000, 1000 + i * 1000);
        CHECK(brought == (i == 3));
    }

    // A fall of 2 s (no falling flag): the clock starts where it ends. The look before it was on the party's floor.
    offlevel::Watch falling;
    offlevel::Facts beside = fell;
    beside.noWayToLead = false;
    CHECK(!ticks(falling, beside, 80.0f, 0.0f, 1000, 1000));
    CHECK(!ticks(falling, fell, 66.0f, -14.0f, 2000, 3000)); // 66, then 52
    CHECK(!ticks(falling, fell, 52.0f, 0.0f, 4000, 6000));
    CHECK(ticks(falling, fell, 52.0f, 0.0f, 7000, 7000));

    // A lift that carries it without a passenger: never while it moves, 3 s after it has stopped.
    offlevel::Watch riding;
    CHECK(!ticks(riding, beside, 30.0f, 0.0f, 1000, 1000));
    CHECK(!ticks(riding, fell, 34.0f, 4.0f, 2000, 9000)); // 34 up to 62
    CHECK(!ticks(riding, fell, 62.0f, 0.0f, 10000, 12000));
    CHECK(ticks(riding, fell, 62.0f, 0.0f, 13000, 13000));

    // Swimming, or falling or jumping by the core's word (the host leaves it out): the clock starts over afterwards.
    offlevel::Watch swim;
    offlevel::Facts water = fell;
    water.afloat = true;
    CHECK(!ticks(swim, water, 59.7f, 0.0f, 1000, 20000));
    CHECK(!ticks(swim, fell, 59.7f, 0.0f, 21000, 23000));
    CHECK(ticks(swim, fell, 59.7f, 0.0f, 24000, 24000));

    // A teleport cut his fall short and the core's falling flag stays set: it counts alone for 5 s, then only his height.
    offlevel::Watch stuck;
    offlevel::Facts flagged = fell;
    flagged.falling = true;
    CHECK(!ticks(stuck, flagged, 59.7f, 0.0f, 1000, 8000));
    CHECK(ticks(stuck, flagged, 59.7f, 0.0f, 9000, 9000));
    // Hanging off the walk mesh the host reads no way for a member with that flag (unread), not "no way".
    offlevel::Watch hanging;
    offlevel::Facts unread = flagged;
    unread.noWayToLead = false;
    unread.wayUnread = true;
    CHECK(!ticks(hanging, unread, 59.7f, 0.0f, 1000, 8000));
    CHECK(ticks(hanging, unread, 59.7f, 0.0f, 9000, 9000));
    unread.falling = false;
    CHECK(!offlevel::Off(unread, party)); // without the flag an unread way says nothing
    // Flag and height both changing: a long fall is never brought up.
    offlevel::Watch dropping;
    CHECK(!ticks(dropping, flagged, 200.0f, -4.0f, 1000, 20000));

    // With a way (stairs) never.
    offlevel::Watch lower;
    CHECK(!ticks(lower, beside, 59.7f, 0.0f, 1000, 30000));

    // Twice a row, 10 s apart; a new row starts over.
    offlevel::Watch capped;
    auto const at = [&capped, &fell](std::uint32_t t, std::size_t step) { return offlevel::Due(capped, true, fell.z, t, step, false); };
    std::vector<std::uint32_t> sent;
    for (std::uint32_t t = 1000; t <= 60000; t += 1000)
        if (at(t, 7))
            sent.push_back(t);
    CHECK((sent == std::vector<std::uint32_t>{ 4000, 14000 }));
    sent.clear();
    for (std::uint32_t t = 61000; t <= 70000; t += 1000)
        if (at(t, 8))
            sent.push_back(t);
    CHECK((sent == std::vector<std::uint32_t>{ 64000 }));
    return 0;
}
