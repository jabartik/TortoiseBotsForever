#pragma once

#include <cstdint>
#include <vector>

// One boot-time pass names the hardcoded id tables this core lacks (#1075). The
// line is one IdCheckSummary (TbIdCheckPure.h) at INFO on "server.loading".
// It also records whether the Riding Turtle spell and item both exist, which
// MountValue::IsAllowedFor reads: until this pass runs (or when either id is
// missing) the turtle is not allowed.

namespace TortoiseBots
{
namespace idcheck
{

// True only after LogBootCheck found both the Turtle spell (30174) and item (23720).
bool RidingTurtleExists();

// True only after LogBootCheck found both camp's tent item and spell on this core.
bool CampExists();

// Resolve the portal, mount, pet-rank and AH-group tables through the live core
// stores and log one summary line.
void LogBootCheck();

// #1250: log an error for each AiPlayerbot.IsolatedStartZones id in `configured` that names no area table row.
// Call it only after PlayerbotAIConfig::Initialize has filled the set (engine EnsureConfig, after a successful load).
void LogIsolatedStartZones(std::vector<std::uint32_t> const& configured);

} // namespace idcheck
} // namespace TortoiseBots
