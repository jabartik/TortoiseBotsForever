#pragma once

// Junk at a run's rests (TortoiseBots.Run.JunkAtRests, default off; #1265): when the run rests with nobody in combat, each host bot of the
// party with fewer than 8 free bag slots throws away grey junk, cheapest stack first, until 8 are free, with the run start's own keep-list
// (ai::ClearRunRestJunk, ai/playerbot/policy/loot/RunRestJunkPolicy.h). At most one clean-up per rest; one log line per rest.

#include <cstdint>

namespace TortoiseBots
{
namespace run
{
struct RunRec;

// Called every tick of a running run: does nothing unless the run's policy phase is Rest, the key is on and the rest has had no clean-up yet.
void ClearRunRestJunk(RunRec& rec, std::uint32_t nowMs);
}
}
