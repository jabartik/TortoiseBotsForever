// Standalone check of host/TbSpellDelayPure.h: how much a pushback the core reported (SMSG_SPELL_DELAYED) adds to the engine's wait. No game types.
//   cd <worktree> && clang++ -std=c++20 -I forever/src forever/tools/test_spell_delay.cpp -o /tmp/test_spell_delay && /tmp/test_spell_delay
#include "host/TbSpellDelayPure.h"

#include <cstdint>
#include <cstdio>
#include <limits>

using TortoiseBots::sd::FailureWaitMs;
using TortoiseBots::sd::IsCancelledCastFailure;
using TortoiseBots::sd::ParsePushbackBound;
using TortoiseBots::sd::PushbackBoundReached;
using TortoiseBots::sd::PushbackCastKey;
using TortoiseBots::sd::PushbackExtraMs;
using TortoiseBots::sd::PushbackTracker;

namespace
{
int failures = 0;
int checks = 0;

void Check(bool ok, char const* what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL: %s\n", what);
    }
}
}

int main()
{
    // The legacy packet case (PlayerbotAIPackets.cpp:202-217) adds a delay of at most 1000 ms to the engine's wait: the bar the engine waits
    // on keeps its length, so the next action does not start before the bar ends.
    Check(PushbackExtraMs(500) == 500, "pushback_500_extends_wait_500");
    // Both ends of the accepted range, and what the core itself sends (500 ms by default, Spell::Delayed at the pin).
    Check(PushbackExtraMs(1) == 1, "pushback_1_extends_wait_1");
    Check(PushbackExtraMs(1000) == 1000, "pushback_1000_extends_wait_1000");
    // Outside the range the legacy handler ignored the packet: the wait is not touched (0 extra), never shortened or invented.
    Check(PushbackExtraMs(0) == 0, "pushback_0_adds_nothing");
    Check(PushbackExtraMs(1001) == 0, "pushback_1001_adds_nothing");
    Check(PushbackExtraMs(-1) == 0, "pushback_negative_adds_nothing");
    Check(PushbackExtraMs(std::numeric_limits<int64_t>::min()) == 0, "pushback_int64_min_adds_nothing");
    Check(PushbackExtraMs(std::numeric_limits<int64_t>::max()) == 0, "pushback_int64_max_adds_nothing");

    // The failure re-arm on a millisecond clock. A 3000 ms bar (engine wait 3000 + react delay) started at t = 10000 ms; the target dies 400 ms
    // in, so the failure lands in the same wall second as the cast start. The legacy whole-second rule does nothing there (the wait would stay
    // ~3 s); the host's rule cuts it to the rest of the 1500 ms global cooldown.
    uint32_t const barWaitMs = 3000 + 100;
    Check(FailureWaitMs(10000, 10400, 1500, 100) == 1100, "failure_same_second_cuts_wait_to_gcd_rest");
    Check(FailureWaitMs(10000, 10400, 1500, 100) < barWaitMs, "failure_same_second_wait_is_cut_below_the_bar");
    Check(FailureWaitMs(10000, 10000, 1500, 100) == 1500, "failure_at_cast_start_waits_the_whole_gcd");
    Check(FailureWaitMs(10000, 11500, 1500, 100) == 100, "failure_at_gcd_end_waits_react_delay");
    Check(FailureWaitMs(10000, 13000, 1500, 100) == 100, "failure_after_gcd_waits_react_delay");
    Check(FailureWaitMs(10000, 10400, 0, 100) == 100, "failure_without_gcd_waits_react_delay");
    Check(FailureWaitMs(10000, 10400, -5, 100) == 100, "failure_negative_gcd_waits_react_delay");
    Check(FailureWaitMs(0xFFFFFF00u, 0x100u, 1500, 100) == 1500 - 0x200u, "failure_across_ms_clock_wrap");

    // The bound key TortoiseBots.Run.CastPushbackBound: 0 keeps today's behaviour exactly; otherwise "<count>,<seconds>"
    // (spaces around the pair allowed) cancels a cast when it has been pushed back more than the count or by more than
    // the seconds beyond its base cast time.
    auto const off = ParsePushbackBound("0");
    Check(off.ok && !off.bound.on, "bound_default_0_is_off");
    Check(!PushbackBoundReached(off.bound, 1000, 1000000), "bound_off_never_reached");
    auto const bound = ParsePushbackBound("5,3");
    Check(bound.ok && bound.bound.on && bound.bound.maxCount == 5 && bound.bound.maxExtraSec == 3, "bound_parses_count_and_seconds");
    Check(!PushbackBoundReached(bound.bound, 5, 3000), "bound_at_limit_not_reached");
    Check(PushbackBoundReached(bound.bound, 6, 0), "bound_count_exceeded_reached");
    Check(PushbackBoundReached(bound.bound, 1, 3001), "bound_extra_exceeded_reached");
    Check(!PushbackBoundReached(bound.bound, 0, 0), "bound_fresh_cast_not_reached");
    Check(ParsePushbackBound(" 5 , 3 ").ok, "bound_spaces_and_spaces_around_comma_ok");
    Check(ParsePushbackBound("5 3").ok, "bound_space_separator_ok");
    Check(!ParsePushbackBound("").ok, "bound_empty_text_rejected");
    Check(!ParsePushbackBound("5").ok, "bound_one_number_rejected");
    Check(!ParsePushbackBound("0,3").ok, "bound_zero_count_rejected");
    Check(!ParsePushbackBound("5,0").ok, "bound_zero_seconds_rejected");
    Check(!ParsePushbackBound("-1,3").ok, "bound_negative_rejected");
    Check(!ParsePushbackBound("5,3,1").ok, "bound_trailing_number_rejected");
    Check(!ParsePushbackBound("5,,3").ok, "bound_double_comma_rejected");
    Check(!ParsePushbackBound("5,3,").ok, "bound_trailing_comma_rejected");
    Check(!ParsePushbackBound("5+3").ok, "bound_plus_separator_rejected");
    Check(!ParsePushbackBound("+5,3").ok, "bound_plus_count_rejected");
    Check(!ParsePushbackBound("5,+3").ok, "bound_plus_seconds_rejected");
    Check(!ParsePushbackBound("5;3").ok, "bound_semicolon_rejected");
    Check(!ParsePushbackBound("abc").ok, "bound_word_rejected");

    // The bound follows the live cast instance (the core's cast id), not the "last spell cast" history: a new cast
    // (an explicit order between engine steps) starts with clean counters, and a delay with no live bar is not counted.
    PushbackCastKey const castA{ 100, 1 };
    PushbackCastKey const castB{ 200, 1 };
    PushbackTracker tracker;
    Check(tracker.SyncCast(castA), "tracker_first_cast_syncs");
    Check(!tracker.SyncCast(castA), "tracker_same_cast_keeps_counters");
    Check(tracker.NoteDelay(500), "tracker_counts_live_cast_delay");
    Check(tracker.count == 1 && tracker.extraMs == 500, "tracker_delay_stored");
    Check(tracker.NoteDelay(500), "tracker_counts_second_delay");
    Check(tracker.count == 2 && tracker.extraMs == 1000, "tracker_two_delays_stored");
    Check(tracker.SyncCast(castB), "tracker_new_cast_resets");
    Check(tracker.count == 0 && tracker.extraMs == 0, "tracker_new_cast_starts_clean");
    Check(tracker.NoteDelay(500) && tracker.count == 1 && tracker.extraMs == 500, "tracker_new_cast_first_hit_is_its_own");
    Check(!tracker.SyncCast(PushbackCastKey{}), "tracker_no_cast_is_not_a_new_cast");
    Check(!tracker.NoteDelay(500), "tracker_ignores_delay_without_live_cast");
    Check(tracker.count == 0 && tracker.extraMs == 0, "tracker_no_cast_clears_counters");
    Check(!tracker.Tracks(castA), "tracker_no_cast_does_not_track");
    Check(tracker.SyncCast(castA) && tracker.Tracks(castA), "tracker_tracks_its_cast");
    Check(!tracker.Tracks(castB), "tracker_does_not_track_another_cast");
    Check(!tracker.Tracks(PushbackCastKey{}), "tracker_does_not_track_empty_close");

    // The bound's own cancellation sends SMSG_SPELL_FAILURE for the cancelled cast id; that failure must not clear a
    // replacement cast of the same spell, while a real failure of another cast still goes through.
    Check(IsCancelledCastFailure(castA.lo, castA.hi, castA.lo, castA.hi), "cancelled_failure_same_cast_suppressed");
    Check(!IsCancelledCastFailure(castB.lo, castB.hi, castA.lo, castA.hi), "cancelled_failure_other_cast_not_suppressed");
    Check(!IsCancelledCastFailure(castA.lo, castA.hi, 0, 0), "cancelled_failure_no_cancel_not_suppressed");

    std::printf("%s: %d checks, %d failed\n", failures ? "FAIL" : "RESULT: PASS", checks, failures);
    return failures ? 1 : 0;
}
