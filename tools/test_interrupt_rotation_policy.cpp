// g++ -std=c++17 -Wall -Wextra tools/test_interrupt_rotation_policy.cpp -o /tmp/test_interrupt_rotation_policy && /tmp/test_interrupt_rotation_policy

#include "../ai/playerbot/policy/combat/InterruptRotationPolicy.h"

#include <algorithm>
#include <cstdint>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

using namespace ai;

int main()
{
    std::cout << "Starting TortoiseBots interrupt-rotation policy tests...\n";

    // Key off: the pick is the old tier, and a listed cast is not read.
    CHECK(InterruptTargetTierFor(false, true, false, false, false) == 0);
    CHECK(InterruptTargetTierFor(false, false, true, false, false) == 1);
    CHECK(InterruptTargetTierFor(false, false, false, false, false) == 1);
    CHECK(InterruptTargetTierFor(false, true, true, true, false) == kInterruptTargetRejected);
    CHECK(InterruptTargetTierFor(false, true, true, false, true) == kInterruptTargetRejected);
    std::cout << "  [PASS] order off: the pre-rotation tiers are unchanged\n";

    // Key on: a listed cast outranks a heal/CC cast, which outranks a plain one.
    CHECK(InterruptTargetTierFor(true, false, true, false, false) == kInterruptTargetListed);
    CHECK(InterruptTargetTierFor(true, true, false, false, false) == kInterruptTargetPriority);
    CHECK(InterruptTargetTierFor(true, false, false, false, false) == kInterruptTargetPlain);
    CHECK(InterruptTargetTierFor(true, true, true, false, false) == kInterruptTargetListed);
    CHECK(InterruptTargetTierFor(true, false, true, true, false) == kInterruptTargetRejected);
    CHECK(InterruptTargetTierFor(true, false, true, false, true) == kInterruptTargetRejected);
    std::cout << "  [PASS] order on: listed beats priority beats plain; claims and charm still reject\n";

    // Plan list membership and the hand-row override.
    std::vector<std::uint32_t> const plan = {5187, 700, 9532};
    CHECK(PlanInterruptListed(plan, 700));
    CHECK(!PlanInterruptListed(plan, 8147));
    CHECK(!PlanInterruptListed(plan, 0));
    CHECK(MustInterruptCast(false, false, true));
    CHECK(!MustInterruptCast(false, false, false));
    CHECK(MustInterruptCast(true, true, false));
    CHECK(!MustInterruptCast(true, false, true)); // the hand rows win: the plan does not add another spell
    std::cout << "  [PASS] plan list and hand rows: a caster with hand rows ignores the plan list\n";

    // Ranking: ready+in range first, nearest first, guid breaks ties; a
    // cooldown or out-of-range kicker falls behind.
    std::vector<InterruptKicker> kickers = {
        {10, true, true, 20.0f},
        {20, true, true, 5.0f},
        {30, false, true, 1.0f},
        {40, true, false, 2.0f},
        {20, true, true, 5.0f}, // duplicate guid is listed once
        {0, true, true, 0.0f},  // no guid is not a kicker
    };
    std::vector<std::uint64_t> order = RankInterruptKickers(kickers);
    CHECK(order.size() == 4);
    CHECK(order[0] == 20); // ready and nearest
    CHECK(order[1] == 10);
    CHECK(order[2] == 40); // ready but out of range
    CHECK(order[3] == 30); // on cooldown
    std::cout << "  [PASS] kickers rank by readiness, range and distance\n";

    // Two kickers at the same distance are ordered by guid, not by the order
    // the group slots were read in.
    std::vector<InterruptKicker> tied = {{90, true, true, 7.0f}, {80, true, true, 7.0f}};
    CHECK(RankInterruptKickers(tied)[0] == 80);
    std::reverse(tied.begin(), tied.end());
    CHECK(RankInterruptKickers(tied)[0] == 80);
    std::cout << "  [PASS] the order does not depend on the input order\n";

    // The pick is the first ALIVE and READY member of the latched order, and
    // it takes the cast at once: a dead or cooling-down member passes the cast
    // to the next ready one without waiting for a backup timer.
    std::uint64_t const group = 9001;
    std::uint64_t const caster = 777;
    std::uint32_t const spell = 5187;
    InterruptRotationRegistry::Clear(group);
    std::vector<InterruptKicker> const first = {
        {10, true, true, 20.0f}, {20, true, true, 5.0f}, {30, true, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1000, first) == 20);
    std::vector<InterruptKicker> const rank0_cooling = {
        {10, true, true, 20.0f}, {20, false, true, 5.0f}, {30, true, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1001, rank0_cooling) == 30);
    // The first-ranked kicker stepped out of reach: the next in-range ready
    // one takes the cast, not a member who would have to walk into it.
    std::vector<InterruptKicker> const rank0_out = {
        {10, true, true, 20.0f}, {20, true, false, 5.0f}, {30, true, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1002, rank0_out) == 30);
    std::vector<InterruptKicker> const rank0_dead = {{20, true, true, 5.0f}, {30, true, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1002, rank0_dead) == 20);
    std::vector<InterruptKicker> const none_ready = {
        {10, false, true, 20.0f}, {20, false, true, 5.0f}, {30, false, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1003, none_ready) == 0);
    // A live kicker missing from the latched order (revived, or joined after
    // the latch) joins its end and takes the cast when nobody ahead can.
    std::vector<InterruptKicker> const outsider = {{40, true, true, 1.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1004, outsider) == 40);
    std::cout << "  [PASS] the next alive kicker whose kick is ready takes the cast at once\n";

    // The order is latched once per fight: a cooldown coming up later does not
    // reshuffle it, and a member who becomes ready again is first again.
    CHECK(InterruptRotationRegistry::RankOf(group, 20, true, 1010) == 0);
    CHECK(InterruptRotationRegistry::RankOf(group, 30, true, 1010) == 1);
    CHECK(InterruptRotationRegistry::RankOf(group, 10, true, 1010) == 2);
    CHECK(InterruptRotationRegistry::RankOf(group, 40, true, 1010) == 3); // revived member at the end
    std::vector<InterruptKicker> const later = {{10, true, true, 1.0f}, {20, true, true, 20.0f}, {30, true, true, 9.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1100, later) == 20);
    std::cout << "  [PASS] the latched order is stable across ticks\n";

    // A fight with no call for longer than the idle window forgets the order,
    // and the next fight ranks again.
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 1100 + kInterruptFightIdleMs + 1, later) == 10);
    std::cout << "  [PASS] a new fight ranks the kickers again\n";

    // A cast's start clock comes from the core's cast bar numbers.
    CHECK(InterruptCastStartMs(2000, 1500, 10000) == 9500);
    CHECK(InterruptCastStartMs(2000, 2000, 10000) == 10000);
    CHECK(InterruptCastStartMs(2000, 0, 10000) == 8000);
    CHECK(InterruptCastStartMs(2000, 2500, 10000) == kInterruptNoAge);
    CHECK(InterruptCastStartMs(0, 0, 10000) == kInterruptNoAge);
    CHECK(InterruptCastStartMs(2000, 1500, 100) == 0);
    std::cout << "  [PASS] the cast start is read from the cast bar\n";

    // One clock per cast, keyed by caster + spell + start: a second listed cast
    // of the same spell within the idle window is a new cast, not the first.
    InterruptRotationRegistry::Clear(group);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 10000, 10000));
    CHECK(!InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 10000 + kInterruptCastStartToleranceMs, 10100));
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 10000 + kInterruptCastStartToleranceMs + 1, 10100));
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5188, 12000, 12100));
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 778, 5187, 12000, 12100));
    std::cout << "  [PASS] the clock is per cast, not per caster\n";

    // One kicker per cast: the claim holds the cast for the picker, a second
    // member cannot claim it, and the event is written once.
    InterruptRotationRegistry::Clear(group);
    std::vector<InterruptKicker> const two = {{10, true, true, 1.0f}, {20, true, true, 2.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 5000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 5000, 5000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 5000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 5005)); // the same picker read again
    CHECK(!InterruptRotationRegistry::ClaimKick(group, 777, 5187, 20, 5010));
    CHECK(!InterruptRotationRegistry::MarkKicked(group, 20, 777, 5187, 5010));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 5010));
    CHECK(InterruptRotationRegistry::NoteKick(group, 20, 777, 5187, 5020) == kInterruptNoRank);
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 5020) == 0);
    CHECK(!InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 5030));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 5030) == kInterruptNoRank);
    std::cout << "  [PASS] one kicker per cast: the claim and the event are single\n";

    // A kick the core accepted but whose bar did not change writes no event,
    // yet the cast stays spent: a teammate does not kick it again.
    InterruptRotationRegistry::Clear(group);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 5500, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 5500, 5500));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 5500));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 5500));
    CHECK(!InterruptRotationRegistry::ClaimKick(group, 777, 5187, 20, 5500 + kInterruptClaimHoldMs));
    CHECK(InterruptRotationRegistry::NoteKick(group, 20, 777, 5187, 5500 + kInterruptClaimHoldMs) ==
        kInterruptNoRank);
    std::cout << "  [PASS] an unconfirmed kick spends the cast without an event\n";

    // A pick whose cast never happens frees the cast for the next ready kicker
    // after the hold, so one refused attempt does not lose the interrupt.
    InterruptRotationRegistry::Clear(group);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 6000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 6000, 6000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 6000));
    CHECK(!InterruptRotationRegistry::ClaimKick(group, 777, 5187, 20, 6000 + kInterruptClaimHoldMs - 1));
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 6000 + kInterruptClaimHoldMs - 1, two) == 10);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 6000 + kInterruptClaimHoldMs, two) == 20);
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 20, 6000 + kInterruptClaimHoldMs));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 20, 777, 5187, 6000 + kInterruptClaimHoldMs));
    CHECK(InterruptRotationRegistry::NoteKick(group, 20, 777, 5187, 6000 + kInterruptClaimHoldMs) == 1);
    std::cout << "  [PASS] a refused pick releases the cast to the next kicker\n";

    // A new cast instance resets the claim and the members passed over on the
    // previous one: a second listed cast within five seconds is kicked again.
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 9000, 9000));
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 9000, two) == 10);
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 9000));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 9000));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 9000) == 0);
    std::cout << "  [PASS] a second listed cast is a new cast\n";

    // Only a listed cast that was observed can be claimed, and the kick
    // event is rate-limited per member across casts.
    InterruptRotationRegistry::Clear(group);
    CHECK(!InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 10000));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 10000) == kInterruptNoRank);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 10000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 10000, 10000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 10000));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 10000));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 10000) == 0);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 10600, 10700));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 10700));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 10700));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 10700) == kInterruptNoRank);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 11800, 11800));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 11800));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 10, 777, 5187, 11800));
    CHECK(InterruptRotationRegistry::NoteKick(group, 10, 777, 5187, 11800) == 0);
    std::cout << "  [PASS] events need an observed cast and are rate-limited\n";

    // A claim that runs out without a kick marks its member done with that
    // cast: the pick passes it to the next member of the order, and never
    // comes back to a member that already let the cast go.
    InterruptRotationRegistry::Clear(group);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 20000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 20000, 20000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 10, 20000));
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 20000 + kInterruptClaimHoldMs, two) == 20);
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 20, 20000 + kInterruptClaimHoldMs));
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true,
        20000 + 2 * kInterruptClaimHoldMs, two) == 0);
    // A ready third kicker (one the fight's order gains) still gets the cast
    // after both claims ran out.
    std::vector<InterruptKicker> const three = {
        {10, true, true, 1.0f}, {20, true, true, 2.0f}, {30, true, true, 3.0f}};
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true,
        20000 + 2 * kInterruptClaimHoldMs, three) == 30);
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 30, 20000 + 2 * kInterruptClaimHoldMs));
    std::cout << "  [PASS] an expired claim passes the cast down the order\n";

    // The skip belongs to one cast instance: the same member takes a new cast
    // of the same spell, and another caster's cast keeps its own skip list.
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 21000, 21000));
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 21000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 778, 5187, 21000, 21000));
    CHECK(InterruptRotationRegistry::PickKicker(group, 778, 5187, true, 21000, two) == 10);
    CHECK(InterruptRotationRegistry::ClaimKick(group, 778, 5187, 10, 21000));
    CHECK(InterruptRotationRegistry::PickKicker(group, 778, 5187, true, 21000 + kInterruptClaimHoldMs, two) == 20);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 21000 + kInterruptClaimHoldMs, two) == 10);
    std::cout << "  [PASS] the pass-over is per cast instance\n";

    // A member the order never had writes no rank: the ring never says 0 for a
    // kicker the party did not rank this fight.
    InterruptRotationRegistry::Clear(group);
    CHECK(InterruptRotationRegistry::PickKicker(group, caster, spell, true, 22000, two) == 10);
    CHECK(InterruptRotationRegistry::ObserveListedCast(group, 777, 5187, 22000, 22000));
    CHECK(InterruptRotationRegistry::ClaimKick(group, 777, 5187, 99, 22000));
    CHECK(InterruptRotationRegistry::MarkKicked(group, 99, 777, 5187, 22000));
    CHECK(InterruptRotationRegistry::NoteKick(group, 99, 777, 5187, 22000) == kInterruptNoRank);
    std::cout << "  [PASS] a kick by a member the order never had writes no rank\n";

    InterruptRotationRegistry::Clear(group);

    // Keep-for-listed: the best ready kicker for the listed caster holds back; the others may spend theirs.
    {
        std::vector<InterruptKicker> const party{ { 10, true, true, 3.0f }, { 20, true, false, 30.0f },
            { 30, false, true, 1.0f } };
        CHECK(InterruptReserveKicker(party) == 10);                     // ready and in reach first
        // out of reach of the listed caster: no reserve, so he kicks what is beside him
        CHECK(InterruptReserveKicker({ { 20, true, false, 30.0f }, { 30, false, true, 1.0f } }) == 0);
        CHECK(InterruptReserveKicker({ { 30, false, true, 1.0f } }) == 0);
        CHECK(InterruptKeptForListed(false, true, 10, 10));             // the reserve keeps its kick
        CHECK(!InterruptKeptForListed(false, true, 20, 10));            // another one is ready: free
        CHECK(!InterruptKeptForListed(false, true, 10, 0));             // nobody ready for him (immune): nobody holds
        CHECK(!InterruptKeptForListed(true, true, 10, 10));             // a listed cast is always taken
        CHECK(!InterruptKeptForListed(false, false, 10, 10));           // no listed caster: kick as before
    }
    // Every bot walks the free listed casters by guid and takes the first that has a reserve.
    {
        auto const reserveOf = [](std::uint64_t caster) -> std::uint64_t
        {
            return caster == 5 ? 0 : caster * 10;       // 5: immune, or nobody reaches him
        };
        CHECK(FightReserve({ { 9, false }, { 7, false } }, reserveOf) == 70);
        CHECK(FightReserve({ { 7, false }, { 5, false } }, reserveOf) == 70);  // the immune one is passed over
        CHECK(FightReserve({ { 9, false }, { 7, true } }, reserveOf) == 90);   // the sheeped one is skipped
        CHECK(FightReserve({ { 5, false } }, reserveOf) == 0);
        CHECK(FightReserve({ { 7, true } }, reserveOf) == 0);
        CHECK(FightReserve({}, reserveOf) == 0);
    }
    std::cout << "  [PASS] the kick kept for a listed cast\n";

    // #210: an Arms warrior in Battle Stance is ready only after a stance swap. He takes the cast when nobody is ready
    // without one, and a rogue or mage that is ready always comes first, as before.
    {
        InterruptKicker const warrior{ 1, true, true, 1.0f, true };
        InterruptKicker const rogue{ 2, true, true, 4.0f };
        InterruptKicker const rogueCooling{ 2, false, true, 4.0f };
        InterruptRotationRegistry::Clear(210);
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 1000, { warrior }) == 1); // the only interrupter
        CHECK(InterruptReserveKicker({ warrior }) == 1);
        CHECK(RankInterruptKickers({ warrior, rogue }).front() == 2); // nearer, but he ranks behind a ready kick
        CHECK(RankInterruptKickers({ warrior, rogueCooling }) == RankInterruptKickers(
            { { 1, false, true, 1.0f }, rogueCooling })); // the order is what it was without him being ready
        CHECK(InterruptReserveKicker({ warrior, rogue }) == 2);
        CHECK(InterruptReserveKicker({ warrior, rogueCooling }) == 1);

        // His claim holds long enough for the swap: an ordinary claim is passed on after 1 s, his after 2.5 s.
        InterruptRotationRegistry::Clear(210);
        InterruptRotationRegistry::ObserveListedCast(210, 50, 7, 900, 1000);
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 1000, { warrior }) == 1);
        CHECK(InterruptRotationRegistry::ClaimKick(210, 50, 7, 1, 1000, true));
        InterruptKicker const swapped{ 1, true, true, 1.0f };
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 2500, { swapped }) == 1); // still his
        CHECK(InterruptRotationRegistry::ClaimKick(210, 50, 7, 1, 2500));
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 3500, { swapped }) == 0); // ran out unkicked

        // A kick that needs no swap takes the cast from a swapping warrior at once.
        InterruptRotationRegistry::Clear(210);
        InterruptRotationRegistry::ObserveListedCast(210, 50, 7, 900, 1000);
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 1000, { warrior, rogueCooling }) == 1);
        CHECK(InterruptRotationRegistry::ClaimKick(210, 50, 7, 1, 1000, true));
        CHECK(InterruptRotationRegistry::PickKicker(210, 50, 7, true, 1200, { warrior, rogue }) == 2);
        CHECK(InterruptRotationRegistry::ClaimKick(210, 50, 7, 2, 1200));
        CHECK(!InterruptRotationRegistry::ClaimKick(210, 50, 7, 1, 1300, true)); // and keeps it
        InterruptRotationRegistry::Clear(210);
    }
    std::cout << "  [PASS] a warrior who must swap stance is the last resort\n";

    std::cout << "All interrupt-rotation policy tests passed.\n";
    return 0;
}
