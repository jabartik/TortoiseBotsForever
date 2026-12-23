// Additions to the hire contract (TbHire.h) that the module's startup wiring calls. The contract's own
// functions stay as they are; this header only carries the add-on capability advertisement, which needs
// the engine config loaded (TbScripts.cpp, OnWorldInitialized) and therefore cannot run at script
// registration time. Built only with TORTOISEBOTS_SLICE1, like TbHire.cpp.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ObjectGuid.h"

class Player;

namespace TortoiseBots
{
namespace hire
{

// Advertises `hiring` when hiring is enabled and `hire-anywhere` only when the fast path is allowed.
void AdvertiseAddonCaps();

// AiPlayerbot.ShamanTankEnabled, for the `.bot hire` parser without the engine config header.
bool ShamanTankEnabled();

// The TBM:FEATURE rows of the hire switches (hiring, hire-max, hire-pvp, hire-anywhere, hire-tier), from the live
// engine config. TbAddonInfo.cpp appends them to `.bot features` / the add-on Info window.
std::vector<std::string> FeatureLines();

// Empty when the hirer meets what the core asks at the entry of this instance map (`access_requirement`); else the
// plain sentence a hire is refused with, before anything is created or charged.
std::string AttunementRefusal(Player* hirer, std::uint32_t mapId);

// A raid job stops because the hirer may no longer enter: `tanks`, `healers`, `dps` and `fee` are its queued hires that
// will not be made or charged (the one that found it out included). False when the job has already reported, so the caller says it instead.
bool StopRaidBatch(ObjectGuid master, std::string const& why, std::uint32_t tanks, std::uint32_t healers,
    std::uint32_t dps, std::uint64_t fee);

} // namespace hire
} // namespace TortoiseBots
