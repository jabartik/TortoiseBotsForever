// What the ground under each exit portal's destination is like (ai/playerbot/policy/travel/IsolatedMapPortalPolicy.h),
// read once and kept.
//
// The capital flag is a terrain read on the destination map. For a map with no live instance the core builds its
// terrain from disk for that one read and drops it again (TerrainMgr keeps a weak_ptr), so reading it on every exit
// check froze the world thread, for seconds on a box short of memory. The server reads all of them once at start, when
// a long read holds up nobody; a landing missed there is read on first use and then kept.
#pragma once

#include "ai/playerbot/policy/travel/IsolatedMapPortalPolicy.h"

#include "SharedDefines.h"

namespace ai
{
    struct TravelPortalExit;
}

namespace tbhost
{
namespace portals
{

// Thread safe.
ai::isolated_portal::Landing LandingOf(ai::TravelPortalExit const& portal, Team team);

// World thread, at server start, before any map or bot update.
void ReadLandingsAtBoot();

} // namespace portals
} // namespace tbhost
