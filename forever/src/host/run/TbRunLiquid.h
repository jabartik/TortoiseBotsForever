// Slice 6, review fix R6 (items 2, 3, 7): the ONE liquid test of the run glue, so no stand, path, move or fact reads liquid a different way.
//
// What it replaces: the facts' pointLiquid and the stand search compared the liquid STATUS for equality (IN_WATER / UNDER_WATER) at a point 0.5 yd above the
// asked z. ForeverCore ORs LIQUID_MAP_OCEAN_FLOOR into the status near the floor (TerrainMgr.cpp:893-895, GridMap.cpp:686-687), so a bot standing on the floor
// of a lava pool read 0x04|0x10 and passed; and a path laid ON the lava surface reads ABOVE_WATER from 0.5 yd up. The rules now:
//  * status: the BITS, as the core's own TerrainInfo::IsInWater (TerrainMgr.cpp:1089): (status & (IN_WATER | UNDER_WATER)) != 0;
//  * level: any liquid present whose level is >= z - kLevelSlackYd refuses (the rule of TerrainIsSwimmableCompat, TbCompat_Unit.h:702-705: in it, under it,
//    walking on it, or within JUMP_HEIGHT above it), at the asked z itself, not above it;
//  * lines: a straight segment (the path's legs, a direct move's line) is sampled every kSegmentSampleYd or less, both ends included, with the same point rule.
// No terrain to ask = refused (do less). The pure part is core-free (tools/test_run_liquid.cpp); the core part is in TbRunLiquid.cpp.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "runtime/DungeonRunTuning.h"

class Map;

namespace TortoiseBots
{
namespace run
{
namespace liquid
{
constexpr std::uint32_t kWaterWalkBit = 0x02;       // ZLiquidStatus WATER_WALK: in the liquid, shallow enough to walk
constexpr std::uint32_t kInWaterBit = 0x04;         // ZLiquidStatus: ABOVE_WATER 0x01, WATER_WALK 0x02, IN_WATER 0x04, UNDER_WATER 0x08, OCEAN_FLOOR 0x10
constexpr std::uint32_t kUnderWaterBit = 0x08;      // (common/Collision/Maps/MapDefines.h:135-139)
constexpr float kLevelSlackYd = 0.6f;               // JUMP_HEIGHT of T's IsSwimmable (GridMap.cpp:1057)
constexpr float kSegmentSampleYd = 1.5f;            // the line is sampled at least this often (the brief: every 1-2 yd)

// The core's IsInWater: the bits, whatever else is ORed in (OCEAN_FLOOR, ABOVE_WATER).
inline bool InWaterBits(std::uint32_t status)
{
    return (status & (kInWaterBit | kUnderWaterBit)) != 0;
}

// One point: `status` and `level` as the core's liquid read gave them (status 0 = no liquid: `level` is not read).
inline bool PointRefused(std::uint32_t status, float level, float z)
{
    if (status == 0)
        return false;
    return InWaterBits(status) || level >= z - kLevelSlackYd;
}

// ---- wading (a run-issued move; the per-row ai::kPlanFlagWadeOk is data, not the gate) ----
// The core's swim threshold: ForeverCore marks a unit UNDER_WATER when the liquid surface is more than its collision
// height above its position (GridMap.cpp:677-680, `delta > collisionHeight`), and the liquid read the module makes asks
// with the core's default collision height (DEFAULT_COLLISION_HEIGHT 2.03128, Object.h:78). Water no deeper than that
// (surface minus the bed, GridMapLiquidData::depth_level) is walked; deeper is swim water and pauses the move.
// Known limit (review low 4): every race uses this default height. A shorter model (gnome, goblin) swims at its own, so
// 1.5-2.0 yd of water can already be swim water for it. Read per race in a later round (RUN-WC-NOTES.md 11.4).
constexpr float kSwimDepthYd = 2.03128f;
static_assert(DungeonRun::RunTuning{}.wadeDepthYd == kSwimDepthYd, "TortoiseBots.Run.WadeDepthYd default is kSwimDepthYd");

// The liquid types a wade may cross: the compat encoding's WATER 0x08 and OCEAN 0x02 (TbCompat_Unit.h
// MAP_LIQUID_TYPE_*). Lava, slime and dark water keep the RFC refusal at any depth: a run's move never wades them.
constexpr std::uint32_t kWadeTypeWater = 0x08;
constexpr std::uint32_t kWadeTypeOcean = 0x02;
constexpr std::uint32_t kWadeTypeMagma = 0x01;
constexpr std::uint32_t kWadeTypeSlime = 0x04;
constexpr std::uint32_t kWadeTypeDarkWater = 0x10;
constexpr std::uint32_t kWadeTypeHazard = kWadeTypeMagma | kWadeTypeSlime | kWadeTypeDarkWater; // any of them in the flags refuses the point

// What a wade move sees at one sample: dry (no liquid at the walked height, so nothing to wade), shallow (liquid up to
// kSwimDepthYd deep and the sample not under its surface), or refused (swimming water, a non-water liquid, or deeper
// than a walk).
enum class WadeWay : std::uint8_t
{
    Dry,
    Shallow,
    Refused,
};

inline WadeWay WadePointOf(std::uint32_t status, float level, float depthLevel, float z, std::uint32_t typeFlags)
{
    if (status == 0)
        return WadeWay::Dry;
    if (!InWaterBits(status) && level < z - kLevelSlackYd)
        return WadeWay::Dry;                                        // the surface lies below the walked point: the rule as before
    if (!(typeFlags & (kWadeTypeWater | kWadeTypeOcean)) || (typeFlags & kWadeTypeHazard))
        return WadeWay::Refused;                                    // lava, slime, dark water: never a wade, however shallow, whatever else is ORed in
    if (status & kUnderWaterBit)
        return WadeWay::Refused;                                    // swimming, or a point under a liquid it is not walking on
    if (level - depthLevel > DungeonRun::Tuning().wadeDepthYd)
        return WadeWay::Refused;                                    // deeper than a wade: the bot would swim
    return WadeWay::Shallow;
}

// ---- the second look (a refusal for depth over a floor the read missed) ----
// The liquid read takes its floor from the sample's own height downwards. Where the walked way lies just under a floor (the
// stone islands of the City of Dalaran: the path runs 0.1-0.3 yd under the stone) the read misses the stone, finds the void
// below and calls a few inches of water 9-60 yd deep. So a sample that is above the surface and refused for that depth alone
// is read once more on a floor up to kFloorLookYd above it: a floor there with no liquid over it makes the sample dry. A
// sample in the liquid (a way that runs in the water, under a pier or a ledge), a floor under the surface, and lava, slime
// and dark water keep their refusal. Samples that are not refused are not looked at again.
constexpr float kFloorLookYd = 0.6f;
constexpr float kFloorReadYd = 0.05f;               // the second liquid read stands this much above the floor found

struct LiquidRead
{
    std::uint32_t status = 0;
    float level = 0.0f;
    float depthLevel = 0.0f;
    std::uint32_t typeFlags = 0;
};

// The wade verdict of one sample. `read(x, y, z)` gives the core's LiquidRead at a point, `floorAt(x, y, fromZ, range)` the
// highest floor from fromZ down to fromZ - range (anything at or under `z` when there is none). `at` keeps the sample's own read.
template <class Read, class Floor>
inline WadeWay WadeSampleOf(float x, float y, float z, Read&& read, Floor&& floorAt, LiquidRead* at = nullptr)
{
    LiquidRead const own = read(x, y, z);
    if (at)
        *at = own;
    WadeWay const way = WadePointOf(own.status, own.level, own.depthLevel, z, own.typeFlags);
    if (way != WadeWay::Refused || (own.status & (kWaterWalkBit | kInWaterBit | kUnderWaterBit)) != 0 ||
        !(own.typeFlags & (kWadeTypeWater | kWadeTypeOcean)) || (own.typeFlags & kWadeTypeHazard))
        return way;
    float const floorZ = floorAt(x, y, z + kFloorLookYd, kFloorLookYd);
    if (!(floorZ > z && floorZ <= z + kFloorLookYd))
        return way;
    LiquidRead const above = read(x, y, floorZ + kFloorReadYd);
    if (InWaterBits(above.status) || (above.status != 0 && above.level > floorZ))
        return way;
    return WadeWay::Dry;
}

// The longest stretch of a route that may stay in the refused liquid it starts in, the way out: a lead standing at a pool's edge
// leaves it within a few yards, so a route that stays in it longer (across the pool to a far stand) is no way out and is refused.
constexpr float kStartPrefixMaxYd = 10.0f;

// The wade rule of a mover that may START in a refused liquid (#947, mara-10: the lead chased a fleeing larva into a damaging pool,
// and every move of the run out of it was refused because the first sample, its own spot, was in slime). The refused samples are
// allowed as ONE contiguous prefix from the origin, the way out; after the first Dry or Shallow sample any refused sample refuses
// the hop, and a refused END (the destination, or a route that never leaves it) always refuses. The same shape as PrefixState (the
// RFC rule below), over the wade verdicts: a mover standing dry or shallow sees no change from the old every-sample rule.
struct WadePrefix
{
    bool seenOk = false;                // a Dry or Shallow sample came
    bool bad = false;                   // a refused sample after one
    bool lastRefused = false;
    bool hasAt = false;                 // the sample that decided: the first refused one after a good one, else the (refused) end
    float atX = 0.0f, atY = 0.0f, atZ = 0.0f;
    float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
    float prefixYd = 0.0f;              // the length of the refused prefix so far (kStartPrefixMaxYd)
    bool started = false;
    void Sample(WadeWay way, float x = 0.0f, float y = 0.0f, float z = 0.0f)
    {
        bool const refused = way == WadeWay::Refused;
        if (started && !seenOk && refused)
            prefixYd += std::sqrt((x - lastX) * (x - lastX) + (y - lastY) * (y - lastY) + (z - lastZ) * (z - lastZ));
        started = true;
        lastRefused = refused;
        lastX = x;
        lastY = y;
        lastZ = z;
        if (!refused)
            seenOk = true;
        else if (!bad && (seenOk || prefixYd > kStartPrefixMaxYd))
        {
            // A refused sample after a good one, or one past the prefix's length: the hop is refused here.
            bad = true;
            hasAt = true;
            atX = x;
            atY = y;
            atZ = z;
        }
    }
    bool Refused() const { return bad || lastRefused; }
    void Where(float& x, float& y, float& z) const
    {
        x = hasAt ? atX : lastX;
        y = hasAt ? atY : lastY;
        z = hasAt ? atZ : lastZ;
    }
};

// A wade hop's line a -> b, sampled like SegmentRefused (every <= kSegmentSampleYd, both ends), in order from a, into `state`.
// `read(x, y, z)` answers WadePointOf for a point.
template <class Read>
inline void SegmentWadeSamples(WadePrefix& state, float ax, float ay, float az, float bx, float by, float bz, Read&& read)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        float const px = ax + t * dx, py = ay + t * dy, pz = az + t * dz;
        state.Sample(read(px, py, pz), px, py, pz);
    }
}

template <class Read>
inline bool SegmentWadeRefused(float ax, float ay, float az, float bx, float by, float bz, Read&& read)
{
    WadePrefix state;
    SegmentWadeSamples(state, ax, ay, az, bx, by, bz, read);
    return state.Refused();
}

// A wade hop's path p[0..n) walked in order (vertices and legs).
template <class Points, class Read>
inline bool PathWadeRefused(Points const& p, std::size_t n, Read&& read)
{
    if (n == 0)
        return false;
    WadePrefix state;
    if (n == 1)
        state.Sample(read(p[0].x, p[0].y, p[0].z), p[0].x, p[0].y, p[0].z);
    for (std::size_t i = 1; i < n; ++i)
        SegmentWadeSamples(state, p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, read);
    return state.Refused();
}

// ---- swimming (AiPlayerbot.DungeonRunSwim: a run-issued move may cross and end in deep water) ----
// One swim sample: Dry (no liquid at the walked height, so the bot walks it), Swim (a liquid the core does not name as
// damaging: water, ocean, a slime without a damage spell, or a liquid with no type flag at all) or Refused (magma, dark
// water, or a liquid that names a damage spell: the run never swims those, whatever the depth). The destination may be
// deep water: unlike a wade, the end is judged by this same rule.
enum class SwimWay : std::uint8_t
{
    Dry,
    Swim,
    Refused,
};

// The liquid types a swim may enter. Magma hurts (the core's own lava damage) and dark water starts its lethal fatigue timer
// (Player.cpp, UNDERWATER_INDARKWATER); any other liquid that names a damage spell is refused too (damageSpell: the liquid
// type record's own SpellID). A slime carries no damage of its own in this core (Player.cpp's slime branch is commented out),
// and a cave WMO's water is stored as slime material (Blackfathom Deeps' deep pool: the module was told slime and refused
// every row of it), so a slime without a damage spell is water. So is a liquid with no type flag at all: the flag comes from
// the liquid type record, and the core's own swim test (IsSwimmable) already reads any such liquid as water.
inline bool SwimWaterOf(std::uint32_t typeFlags, bool damageSpell)
{
    return (typeFlags & (kWadeTypeMagma | kWadeTypeDarkWater)) == 0 && !damageSpell;
}

// A run move's destination counts as wet only when the point itself lies in the liquid (WATER_WALK, IN_WATER or UNDER_WATER,
// whatever else is ORed in, e.g. OCEAN_FLOOR) and the liquid is one a swim may enter. ABOVE_WATER is a point over the surface
// -- a bridge across a pool, the pool seen from above -- and keeps the land rule, so the 80-yd wet-stretch cap still bounds it.
inline bool WetTargetOf(std::uint32_t status, std::uint32_t typeFlags, bool damageSpell)
{
    return (status & (kWaterWalkBit | kInWaterBit | kUnderWaterBit)) != 0 && SwimWaterOf(typeFlags, damageSpell);
}

inline SwimWay SwimPointOf(std::uint32_t status, float level, float depthLevel, float z, std::uint32_t typeFlags,
    bool damageSpell = false)
{
    (void)level;
    (void)depthLevel;
    (void)z;
    if (status == 0)
        return SwimWay::Dry;
    if (!SwimWaterOf(typeFlags, damageSpell))
        return SwimWay::Refused;
    return SwimWay::Swim;
}

// The longest single wet stretch of a route: a swim line (the core's straight answer) is bounded at 80 yd, and a route that runs
// wet for longer than this refuses too (the bot would be in the water for an unbounded swim, patches of dry land in a lake count
// as a break).
constexpr float kSwimMaxLineYd = 80.0f;

struct SwimState
{
    bool refused = false;
    float wetYd = 0.0f;                 // the current contiguous wet stretch
    float longestWetYd = 0.0f;          // the longest one sampled
    bool decided = false;               // a sample refused
    float atX = 0.0f, atY = 0.0f, atZ = 0.0f;   // the first refused sample
    std::uint32_t samples = 0;
    // A run move to a wet point follows the plan's own route, bounded by the order's distance cap, so its swim part sets 0.
    float capYd = kSwimMaxLineYd;
    // #947 (mara-10): a run MOVE of a bot that stands in a damaging liquid (the lead chased a fleeing unit into it) may start there:
    // the refused samples are the way out as ONE contiguous prefix from the origin (like WadePrefix), the route must then leave it
    // and stay out, and a route that never leaves it refuses at Finish(). Off (the default): every refused sample refuses, as a
    // stand's route does.
    bool startPrefixOk = false;
    bool seenOk = false;                // a sample that is not refused came
    bool pendingStart = false;          // refused samples seen from the origin on, held until the route leaves them
    float pendX = 0.0f, pendY = 0.0f, pendZ = 0.0f;
    float prefixYd = 0.0f;              // the length of the held start prefix so far (kStartPrefixMaxYd)
    bool AbsorbStartRefusal(float x, float y, float z, float spacing = 0.0f)
    {
        if (!startPrefixOk || seenOk)
            return false;
        if (!pendingStart)
        {
            pendingStart = true;
            pendX = x;
            pendY = y;
            pendZ = z;
        }
        prefixYd += spacing;
        return prefixYd <= kStartPrefixMaxYd; // past the length: not absorbed, the sample refuses
    }
    // The route's end: a start prefix that never left the liquid is the refusal.
    bool Finish()
    {
        if (pendingStart && !seenOk)
            RefuseAt(pendX, pendY, pendZ);
        return refused;
    }
    void RefuseAt(float x, float y, float z)
    {
        if (!decided)
        {
            decided = true;
            atX = x;
            atY = y;
            atZ = z;
        }
        refused = true;
        wetYd = 0.0f;
    }
    void Sample(SwimWay way, float spacing, float x, float y, float z)
    {
        ++samples;
        if (way == SwimWay::Refused)
        {
            if (AbsorbStartRefusal(x, y, z, spacing))
            {
                wetYd = 0.0f;
                return;
            }
            RefuseAt(x, y, z);
            return;
        }
        seenOk = true;
        if (way == SwimWay::Dry)
        {
            wetYd = 0.0f;
            return;
        }
        wetYd += spacing;
        longestWetYd = std::max(longestWetYd, wetYd);
        if (capYd > 0.0f && wetYd > capYd)
            RefuseAt(x, y, z);
    }
};

// A straight line a -> b, sampled like SegmentRefused (every <= kSegmentSampleYd, both ends, in order), into `s`.
template <class Read>
inline void SegmentSwimSamples(SwimState& s, float ax, float ay, float az, float bx, float by, float bz, Read&& read)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    float prevX = ax, prevY = ay, prevZ = az;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        float const px = ax + t * dx, py = ay + t * dy, pz = az + t * dz;
        float const spacing = i == 0 ? 0.0f : std::sqrt((px - prevX) * (px - prevX) + (py - prevY) * (py - prevY) +
            (pz - prevZ) * (pz - prevZ));
        s.Sample(read(px, py, pz), spacing, px, py, pz);
        prevX = px;
        prevY = py;
        prevZ = pz;
    }
}

template <class Read>
inline bool SegmentSwimRefused(float ax, float ay, float az, float bx, float by, float bz, Read&& read, SwimState* state = nullptr)
{
    SwimState local;
    SwimState& s = state ? *state : local;
    SegmentSwimSamples(s, ax, ay, az, bx, by, bz, read);
    return s.Finish();
}

// A swim path p[0..n) walked in order (vertices and legs), sampled into one state so a wet stretch that spans vertices is
// measured whole.
template <class Points, class Read>
inline bool PathSwimRefused(Points const& p, std::size_t n, Read&& read, SwimState* state = nullptr)
{
    SwimState local;
    SwimState& s = state ? *state : local;
    if (n == 0)
        return false;
    if (n == 1)
        s.Sample(read(p[0].x, p[0].y, p[0].z), 0.0f, p[0].x, p[0].y, p[0].z);
    for (std::size_t i = 1; i < n; ++i)
        SegmentSwimSamples(s, p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, read);
    return s.Finish();
}

// TortoiseBots.Run.RetryRefusedMove: whether the straight line a -> b lies in one body of water: at most `maxYd` long and every
// sample (<= kSegmentSampleYd, both ends) at or under the surface of a swimmable liquid, the same surface all the way. `probe`
// answers a LiquidProbe; a point not read, dry, above the water or in another liquid refuses.
constexpr float kSameWaterYd = 0.5f;
template <class Probe>
inline bool OneWaterLine(float ax, float ay, float az, float bx, float by, float bz, float maxYd, Probe&& probe)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    if (!(length <= maxYd))
        return false;
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    float surface = 0.0f;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        auto const at = probe(ax + t * dx, ay + t * dy, az + t * dz);
        if (!at.known || at.status == 0 || !PointRefused(at.status, at.level, az + t * dz) ||
            !SwimWaterOf(at.typeFlags, at.damageSpell) || (i != 0 && std::fabs(at.level - surface) > kSameWaterYd))
            return false;
        if (i == 0)
            surface = at.level;
    }
    return true;
}

// Deep water at a point: a liquid SwimWaterOf (water, ocean, a slime without a damage spell, or no type flag when the core
// names no damage) and its bed more than a body height under the surface (BotSwimPolicy.h IsDeep): shallower water is waded.
// The caller substitutes the swim z for a plan point.
inline bool SwimDeepPointOf(std::uint32_t status, float level, float depthLevel, std::uint32_t typeFlags, float collisionHeight,
    bool damageSpell = false)
{
    if (status == 0)
        return false;
    if (!SwimWaterOf(typeFlags, damageSpell))
        return false;
    return level - depthLevel > collisionHeight;
}

// Which part of a run move to a wet point refused: the land part before the water entry, or the swim part in the water.
enum class RunWetPart : std::uint8_t
{
    None,
    Land,
    Water,
};

// A run move whose destination is non-damaging liquid (DungeonRunSwim): the route walks its dry and shallow part (the wade
// rule) up to the water entry and swims from there (every sample a SwimWaterOf liquid, the destination included). The 80-yd
// straight-swim line cap does not apply: the route is the plan's own path and the order's distance cap bounds the move, so a
// wet point 100+ yd down a pool is still the run's own move. `wadeAt` answers WadePointOf, `swimAt` SwimPointOf. A dry patch
// inside the pool breaks the swim: the samples after it are read as the walk part again.
template <class Points, class WadeRead, class SwimRead>
inline bool RunMoveToWetRefused(Points const& p, std::size_t n, WadeRead&& wadeAt, SwimRead&& swimAt, SwimState* state = nullptr,
    RunWetPart* part = nullptr)
{
    SwimState local;
    SwimState& s = state ? *state : local;
    s.capYd = 0.0f;
    if (part)
        *part = RunWetPart::None;
    if (n == 0)
        return false;
    bool inWater = false;
    auto const sample = [&](float x, float y, float z, float spacing) -> bool
    {
        SwimWay const wet = swimAt(x, y, z);
        if (!inWater && wet == SwimWay::Swim)
            inWater = true;
        if (!inWater)
        {
            if (wet == SwimWay::Refused || wadeAt(x, y, z) == WadeWay::Refused)
            {
                if (s.AbsorbStartRefusal(x, y, z, spacing))
                    return false;               // a start in a damaging liquid: the way out (SwimState::startPrefixOk)
                s.RefuseAt(x, y, z);
                if (part)
                    *part = RunWetPart::Land;
                return true;
            }
            s.Sample(SwimWay::Dry, spacing, x, y, z);
            return false;
        }
        if (wet == SwimWay::Refused)
        {
            s.RefuseAt(x, y, z);
            if (part)
                *part = RunWetPart::Water;
            return true;
        }
        if (wet == SwimWay::Dry)
            inWater = false;
        s.Sample(wet, spacing, x, y, z);
        return false;
    };
    if (n == 1)
    {
        if (sample(p[0].x, p[0].y, p[0].z, 0.0f))
            return true;
        return s.Finish();
    }
    for (std::size_t i = 1; i < n; ++i)
    {
        float const ax = p[i - 1].x, ay = p[i - 1].y, az = p[i - 1].z;
        float const bx = p[i].x, by = p[i].y, bz = p[i].z;
        float const dx = bx - ax, dy = by - ay, dz = bz - az;
        float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
        std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
        for (std::size_t j = 0; j <= steps; ++j)
        {
            float const t = static_cast<float>(j) / static_cast<float>(steps);
            float const spacing = j == 0 ? 0.0f : length / static_cast<float>(steps);
            if (sample(ax + t * dx, ay + t * dy, az + t * dz, spacing))
                return true;
        }
    }
    return s.Finish();
}

// The same rule over one straight line (no path points): the caller's start to the wet destination.
template <class WadeRead, class SwimRead>
inline bool SegmentRunMoveToWetRefused(float ax, float ay, float az, float bx, float by, float bz, WadeRead&& wadeAt,
    SwimRead&& swimAt, SwimState* state = nullptr, RunWetPart* part = nullptr)
{
    struct Point
    {
        float x, y, z;
    };
    Point const line[2] = { { ax, ay, az }, { bx, by, bz } };
    return RunMoveToWetRefused(line, 2, wadeAt, swimAt, state, part);
}

// A wade hop's samples, with the deepest wet one kept: the live log line of a wet hop (the sampled depth and the core's
// liquid status there), so the next live run says what it waded instead of only that it walked.
struct WadeSample
{
    std::uint32_t samples = 0;          // every point sampled
    std::uint32_t wetSamples = 0;       // the samples with liquid at the walked height
    bool refused = false;               // kept is a refused sample (swimming or deeper than kSwimDepthYd)
    WadePrefix prefix;                  // the move rule over the samples in order: Refused() is the hop's verdict (a wet start is the way out)
    std::uint32_t status = 0;           // the core's status at the kept sample
    float depth = 0.0f;                 // its surface minus the ground under it: the water the bot would stand in
    float x = 0.0f, y = 0.0f, z = 0.0f; // the kept sample
    // A refused sample replaces a wading one; between samples of the same kind the deeper stays.
    void Keep(WadeWay way, std::uint32_t statusAt, float depthAt, float px, float py, float pz)
    {
        ++samples;
        prefix.Sample(way, px, py, pz);
        if (way == WadeWay::Dry)
            return;
        ++wetSamples;
        bool const refuse = way == WadeWay::Refused;
        bool const better = wetSamples == 1 || (refuse != refused ? refuse : depthAt > depth);
        if (refuse)
            refused = true;
        if (!better)
            return;
        status = statusAt;
        depth = depthAt;
        x = px;
        y = py;
        z = pz;
    }
};

// A wade hop's line a -> b, sampled like SegmentWadeRefused, accumulating into `out`: true when the hop so far refuses (the wade
// prefix rule: a refused start that the route leaves is no refusal).
bool SegmentWadeTraceOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz, WadeSample& out);

// A wade hop's path p[0..n) walked in order (vertices and legs).
template <class Points>
inline bool PathWadeTraceOnMap(Map* map, Points const& p, std::size_t n, WadeSample& out)
{
    if (n == 0)
        return false;
    if (n == 1)
    {
        WadeSample one;
        SegmentWadeTraceOnMap(map, p[0].x, p[0].y, p[0].z, p[0].x, p[0].y, p[0].z, one);
        out = one;
        return one.prefix.Refused();
    }
    for (std::size_t i = 1; i < n; ++i)
        SegmentWadeTraceOnMap(map, p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, out);
    return out.prefix.Refused();
}

// The samples of a line a -> b: ceil(length / kSegmentSampleYd) + 1 points, both ends included. `refused(x, y, z)` is the point rule.
template <class Refused>
inline bool SegmentRefused(float ax, float ay, float az, float bx, float by, float bz, Refused&& refused)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        if (refused(ax + t * dx, ay + t * dy, az + t * dz))
            return true;
    }
    return false;
}

// A path as points p[0..n): refused when any vertex or any leg between two is. `Points` holds elements with x, y, z.
template <class Points, class Refused>
inline bool PathRefused(Points const& p, std::size_t n, Refused&& refused)
{
    if (n == 1)
        return refused(p[0].x, p[0].y, p[0].z);
    for (std::size_t i = 1; i < n; ++i)
        if (SegmentRefused(p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, refused))
            return true;
    return false;
}

// ---- a MOVE of a bot that may start in liquid (R6 round 2) ----
// A mover that already stands in water or lava must be able to walk out of it, but ONLY out of it: the wet samples of its route are allowed as ONE contiguous
// prefix from the origin; after the first dry sample every wet sample refuses, and a wet destination (the last sample) always refuses. So: wet -> dry is
// accepted; wet -> wet (submerged all the way, or ending in liquid) is refused; wet -> dry -> wet is refused; a dry origin is the same rule with an empty prefix.
// Used at validation (the run executor's judge) and at execution (the move-direct verb): the same samples, the same answer.
struct PrefixState
{
    bool seenDry = false;
    bool lastWet = false;
    bool bad = false;
    bool hasAt = false;                 // the first sample that decided the refusal (a wet sample after a dry one, else the wet last sample): for the refusal text
    float atX = 0.0f, atY = 0.0f, atZ = 0.0f;
    float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
    void Sample(bool wet, float x = 0.0f, float y = 0.0f, float z = 0.0f)
    {
        lastWet = wet;
        lastX = x;
        lastY = y;
        lastZ = z;
        if (!wet)
            seenDry = true;
        else if (seenDry && !bad)
        {
            bad = true;
            hasAt = true;
            atX = x;
            atY = y;
            atZ = z;
        }
    }
    bool Refused() const { return bad || lastWet; }
    // Where it was refused: the first wet-after-dry sample, else the (wet) end of the route.
    void Where(float& x, float& y, float& z) const
    {
        x = hasAt ? atX : lastX;
        y = hasAt ? atY : lastY;
        z = hasAt ? atZ : lastZ;
    }
};

// A straight line a -> b, sampled like SegmentRefused (every <= kSegmentSampleYd, both ends), in order from a.
template <class Refused>
inline void SegmentSamples(PrefixState& state, float ax, float ay, float az, float bx, float by, float bz, Refused&& refused)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        float const px = ax + t * dx, py = ay + t * dy, pz = az + t * dz;
        state.Sample(refused(px, py, pz), px, py, pz);
    }
}

template <class Refused>
inline bool SegmentPrefixRefused(float ax, float ay, float az, float bx, float by, float bz, Refused&& refused, PrefixState* where = nullptr)
{
    PrefixState state;
    SegmentSamples(state, ax, ay, az, bx, by, bz, refused);
    if (where)
        *where = state;
    return state.Refused();
}

// A path p[0..n) walked in order (vertices and legs).
template <class Points, class Refused>
inline bool PathPrefixRefused(Points const& p, std::size_t n, Refused&& refused, PrefixState* where = nullptr)
{
    PrefixState state;
    if (n == 0)
        return false;
    if (n == 1)
        state.Sample(refused(p[0].x, p[0].y, p[0].z), p[0].x, p[0].y, p[0].z);
    for (std::size_t i = 1; i < n; ++i)
        SegmentSamples(state, p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, refused);
    if (where)
        *where = state;
    return state.Refused();
}

// ---- #1265: the run's own walk out of a damaging liquid (LiquidExitTick's order, and only that order) ----
// A bot standing in magma, dark water or a damage-spell liquid is led out by the run. The swim rule's 10 yd start prefix (kStartPrefixMaxYd) and
// the wade rule's refusal of every wet sample after the first dry one judged that walk like a step move, and refused a way out of 12 yd (the
// pool at The Shaper's Terrace is 17 yd wide) while the bot lost a tenth of its health every second. The exit judge: damaging samples only count
// (a stretch of plain water on the way is no hazard of this walk), ONE wet prefix from the start of at most kExitPrefixMaxYd, any wet sample after
// a dry one refuses, and a wet end refuses. Every other order keeps kStartPrefixMaxYd.
constexpr float kExitPrefixMaxYd = 30.0f;

// A damaging liquid: magma, dark water, or any liquid that names a damage spell (the swim rule's refusal, SwimWaterOf); water and a slime
// without a damage spell are none.
inline bool ExitDamaging(std::uint32_t typeFlags, bool damageSpell)
{
    return !SwimWaterOf(typeFlags, damageSpell);
}

// One sample: wet when a damaging liquid touches the bot there (contact bits, WATER_WALK included) or its surface lies at or above the point's
// z less the slack (the exit search's own rule, kLevelSlackYd). A 0x01 sample (over the surface) more than the slack above it is dry.
inline bool ExitPointWet(std::uint32_t status, float level, float z, std::uint32_t typeFlags, bool damageSpell)
{
    if (status == 0 || !ExitDamaging(typeFlags, damageSpell))
        return false;
    return (status & (kWaterWalkBit | kInWaterBit | kUnderWaterBit)) != 0 || level >= z - kLevelSlackYd;
}

struct ExitPrefix
{
    bool started = false;
    bool seenDry = false;
    bool lastWet = false;
    bool bad = false;
    bool hasAt = false;
    float atX = 0.0f, atY = 0.0f, atZ = 0.0f;
    float lastX = 0.0f, lastY = 0.0f, lastZ = 0.0f;
    float prefixYd = 0.0f;              // the length of the wet prefix, up to and including the step onto the first dry sample
    void Sample(bool wet, float x = 0.0f, float y = 0.0f, float z = 0.0f)
    {
        if (started && !seenDry)
            prefixYd += std::sqrt((x - lastX) * (x - lastX) + (y - lastY) * (y - lastY) + (z - lastZ) * (z - lastZ));
        started = true;
        lastWet = wet;
        lastX = x;
        lastY = y;
        lastZ = z;
        if (!wet)
            seenDry = true;
        if (!bad && ((wet && seenDry) || prefixYd > kExitPrefixMaxYd))
        {
            bad = true;
            hasAt = true;
            atX = x;
            atY = y;
            atZ = z;
        }
    }
    bool Refused() const { return bad || lastWet; }
    void Where(float& x, float& y, float& z) const
    {
        x = hasAt ? atX : lastX;
        y = hasAt ? atY : lastY;
        z = hasAt ? atZ : lastZ;
    }
};

// A straight line a -> b sampled like SegmentRefused (every <= kSegmentSampleYd, both ends), in order from a, into `state`.
template <class Read>
inline void SegmentExitSamples(ExitPrefix& state, float ax, float ay, float az, float bx, float by, float bz, Read&& wetAt)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = std::sqrt(dx * dx + dy * dy + dz * dz);
    std::size_t const steps = length > kSegmentSampleYd ? static_cast<std::size_t>(std::ceil(length / kSegmentSampleYd)) : 1;
    for (std::size_t i = 0; i <= steps; ++i)
    {
        float const t = static_cast<float>(i) / static_cast<float>(steps);
        float const px = ax + t * dx, py = ay + t * dy, pz = az + t * dz;
        state.Sample(wetAt(px, py, pz), px, py, pz);
    }
}

// A path p[0..n) walked in order (vertices and legs). `wetAt(x, y, z)` answers ExitPointWet for a point.
template <class Points, class Read>
inline bool PathExitRefused(Points const& p, std::size_t n, Read&& wetAt, ExitPrefix* where = nullptr)
{
    ExitPrefix state;
    if (n == 0)
        return false;
    if (n == 1)
        state.Sample(wetAt(p[0].x, p[0].y, p[0].z), p[0].x, p[0].y, p[0].z);
    for (std::size_t i = 1; i < n; ++i)
        SegmentExitSamples(state, p[i - 1].x, p[i - 1].y, p[i - 1].z, p[i].x, p[i].y, p[i].z, wetAt);
    if (where)
        *where = state;
    return state.Refused();
}

// The exit judge with the way's length: the length of the route p[0..n) (walked from the bot's spot) when PathExitRefused takes it, -1 when it
// refuses it. The one judge of a walk out, the run's and the leave-the-magma reaction's.
template <class Points, class Read>
inline float ExitWayYd(Points const& p, std::size_t n, Read&& wetAt)
{
    if (n < 2 || PathExitRefused(p, n, wetAt))
        return -1.0f;
    float total = 0.0f;
    for (std::size_t i = 1; i < n; ++i)
    {
        float const dx = p[i].x - p[i - 1].x, dy = p[i].y - p[i - 1].y, dz = p[i].z - p[i - 1].z;
        total += std::sqrt(dx * dx + dy * dy + dz * dz);
    }
    return total;
}

template <class Read>
inline bool SegmentExitRefused(float ax, float ay, float az, float bx, float by, float bz, Read&& wetAt, ExitPrefix* where = nullptr)
{
    ExitPrefix state;
    SegmentExitSamples(state, ax, ay, az, bx, by, bz, wetAt);
    if (where)
        *where = state;
    return state.Refused();
}

// ---- the core half (TbRunLiquid.cpp, TORTOISEBOTS_SLICE1 only): the same rules over the map's terrain ----
bool PointRefusedOnMap(Map* map, float x, float y, float z);

// One point's liquid as the core reads it: its status, the surface level and the ground under the liquid (the core's
// depth_level). A move refused for liquid logs these at the sampled point, so the live log says what it met (depth and
// status) and not only where. `known` is false when there is no terrain to ask (the rule refuses, do less).
struct LiquidProbe
{
    bool known = false;
    std::uint32_t status = 0;
    std::uint32_t typeFlags = 0;        // the answer's liquid type flags (WATER, OCEAN, MAGMA, SLIME, DARK_WATER)
    std::uint32_t entry = 0;            // the liquid type id the core named (0: none)
    bool damageSpell = false;           // that liquid type names a damage spell (its SpellID): a damaging liquid
    float level = 0.0f;
    float depthLevel = 0.0f;
    float Depth() const { return status != 0 ? level - depthLevel : 0.0f; }
};
LiquidProbe ProbeOnMap(Map* map, float x, float y, float z);
bool SegmentRefusedOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz);
WadeWay WadePointOnMap(Map* map, float x, float y, float z);
bool SegmentWadeRefusedOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz);
// The swim rule over the map's terrain: water and ocean pass, magma, dark water and a damaging liquid refuse, and a wet stretch longer than
// kSwimMaxLineYd refuses. The destination may be deep water.
SwimWay SwimPointOnMap(Map* map, float x, float y, float z);
bool SegmentSwimRefusedOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz, SwimState* state = nullptr);
// OneWaterLine over the map's terrain.
bool OneWaterLineOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz, float maxYd);
template <class Points>
inline bool PathSwimRefusedOnMap(Map* map, Points const& p, std::size_t n, SwimState* state = nullptr)
{
    return PathSwimRefused(p, n, [map](float x, float y, float z) { return SwimPointOnMap(map, x, y, z); }, state);
}
// A diagnostic for `.tb where`: the liquid at (x, y, z) itself and the nearest wet floor cells on a grid of `step` yd within `radius` (the floor under each cell asked
// with the run rule): one line each, at most `maxLines`. For live checks near lava; no state, one terrain read per cell.
std::vector<std::string> DescribeAround(Map* map, float x, float y, float z, float radius, float step, std::size_t maxLines);
bool SegmentPrefixRefusedOnMap(Map* map, float ax, float ay, float az, float bx, float by, float bz);   // the move rule above
// #1265: the exit judge's point over the map's terrain (ExitPointWet on the probe). No terrain to ask: wet (refused, do less).
bool ExitPointWetOnMap(Map* map, float x, float y, float z);
}
}
}
