// `.tb probe` for the offline plan scout: the rules of the server floor, liquid and navmesh probe, core-free so a unit test
// can prove them (forever/tools/test_probe_query.cpp). The handler is host/TbProbeQuery.cpp; here live the argument forms,
// the one-line answer's fields, the refusal codes and the rate limit (the same bucket rules as `.tb los`).
//
//   .tb probe <character> <x,y,z> [<x,y,z>]
//
// The character is a GM or a host bot parked in the map's instance, the same rule as `.tb plan <plan> check <character>`.
// The answer is ONE line, whatever happened:
//
//   probe map=<id> a=<x,y,z> floor_z=<z|none> liquid=<none|water|deep|magma|slime>
//      [b=<x,y,z> path=<normal|incomplete|nopath|shortcut> path_len=<yd> end=<x,y,z> end_gap=<yd> points=<n>]
//      [reason=<code>]
//
// floor_z and liquid are read at point a, even when b is given. A key whose fact was not read (a refused query) prints
// empty; reason= is the refusal: bad-argument, unknown-unit, not-in-world, no-access or rate.
#pragma once

#include "host/TbLosQueryPure.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace TortoiseBots
{
namespace probeq
{
using losq::RateBucket;
using losq::Reason;
using losq::Vec3;

using losq::ReasonCode;

// The core's path type bits (PathFinder.h / PathGenerator.h): NORMAL 1, SHORTCUT 2, INCOMPLETE 4, NOPATH 8,
// NOT_USING_PATH 0x10. A straight-line fallback (SHORTCUT or NOT_USING_PATH) is no navmesh route of its own.
constexpr std::uint32_t kPathNormal = 0x01;
constexpr std::uint32_t kPathShortcut = 0x02;
constexpr std::uint32_t kPathIncomplete = 0x04;
constexpr std::uint32_t kPathNoPath = 0x08;
constexpr std::uint32_t kPathNotUsingPath = 0x10;

enum class PathKind
{
    Normal,
    Incomplete,
    NoPath,
    Shortcut,
};

inline PathKind PathKindOf(bool calculated, std::uint32_t type)
{
    if (!calculated || (type & kPathNoPath))
        return PathKind::NoPath;
    if ((type & kPathShortcut) || (type & kPathNotUsingPath))
        return PathKind::Shortcut;
    if ((type & kPathIncomplete) || !(type & kPathNormal))
        return PathKind::Incomplete;
    return PathKind::Normal;
}

inline char const* PathKindName(PathKind kind)
{
    switch (kind)
    {
        case PathKind::Normal:     return "normal";
        case PathKind::Incomplete: return "incomplete";
        case PathKind::NoPath:     return "nopath";
        case PathKind::Shortcut:   return "shortcut";
    }
    return "nopath";
}

// The core's liquid status bits (MapDefines.h:135-139): ABOVE_WATER 0x01, WATER_WALK 0x02, IN_WATER 0x04,
// UNDER_WATER 0x08, OCEAN_FLOOR 0x10. A deep (swimming) liquid is UNDER_WATER; magma and slime come from the liquid's own
// type flags and win over the depth word.
constexpr std::uint32_t kLiquidUnderWater = 0x08;

enum class LiquidKind
{
    None,
    Water,
    Deep,
    Magma,
    Slime,
};

inline LiquidKind LiquidOf(std::uint32_t status, bool magma, bool slime)
{
    if (status == 0)
        return LiquidKind::None;
    if (magma)
        return LiquidKind::Magma;
    if (slime)
        return LiquidKind::Slime;
    if (status & kLiquidUnderWater)
        return LiquidKind::Deep;
    return LiquidKind::Water;
}

inline char const* LiquidName(LiquidKind kind)
{
    switch (kind)
    {
        case LiquidKind::None:  return "none";
        case LiquidKind::Water: return "water";
        case LiquidKind::Deep:  return "deep";
        case LiquidKind::Magma: return "magma";
        case LiquidKind::Slime: return "slime";
    }
    return "none";
}

struct Query
{
    std::string character;  // the character/bot name as typed (the handler lowers it for the lookup)
    std::string charWord;   // the raw word (for a refusal echo)
    std::string aWord;
    std::string bWord;
    Vec3 a;
    Vec3 b;
    bool hasB = false;
};

struct QueryResult
{
    Query query;
    Reason reason = Reason::None;
};

// A character name as the core allows one (letters and digits, never a leading digit), the same rule as a `.tb los` name.
inline bool ParseCharacterName(std::string_view word)
{
    if (word.empty() || word.size() > losq::kMaxNameLength)
        return false;
    if (losq::detail::Lower(word) == "target")
        return false;
    for (std::size_t i = 0; i < word.size(); ++i)
        if (!losq::detail::IsNameChar(word[i], i == 0))
            return false;
    return true;
}

inline bool ParsePosition(std::string_view word, Vec3& out)
{
    if (word.find(',') == std::string_view::npos)
        return false;
    return losq::detail::ParseCoords(word, out);
}

// `.tb probe <character> <x,y,z> [<x,y,z>]`: two or three words; the first is a character name, every other is a position.
inline QueryResult ParseQuery(std::vector<std::string> const& words)
{
    QueryResult result;
    if (words.size() < 2 || words.size() > 3)
    {
        result.reason = Reason::BadArgument;
        return result;
    }
    result.query.charWord = words[0];
    result.query.aWord = words[1];
    if (words.size() == 3)
    {
        result.query.hasB = true;
        result.query.bWord = words[2];
    }
    if (!ParseCharacterName(words[0]) || !ParsePosition(words[1], result.query.a))
    {
        result.reason = Reason::BadArgument;
        return result;
    }
    if (result.query.hasB && !ParsePosition(words[2], result.query.b))
    {
        result.reason = Reason::BadArgument;
        return result;
    }
    result.query.character = words[0];
    return result;
}

struct Answer
{
    Reason reason = Reason::None;
    bool mapKnown = false;
    std::uint32_t mapId = 0;
    bool aKnown = false;
    Vec3 a;
    std::string aText;
    bool floorKnown = false;
    float floorZ = 0.0f;
    bool liquidKnown = false;
    LiquidKind liquid = LiquidKind::None;
    bool hasB = false;
    bool bKnown = false;
    Vec3 b;
    std::string bText;
    bool pathKnown = false;
    PathKind path = PathKind::NoPath;
    float pathLen = 0.0f;
    Vec3 end;
    float endGap = 0.0f;
    std::uint32_t points = 0;
};

inline std::string FormatYards(float yards)
{
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.1f", yards);
    return buffer;
}

inline std::string FormatZ(float z)
{
    char buffer[48];
    std::snprintf(buffer, sizeof(buffer), "%.2f", z);
    return buffer;
}

// The published answer line (without the caller's #token). Keys in order: map, a, floor_z, liquid, then when b was asked
// b, path, path_len, end, end_gap, points, then reason on a refusal. Facts that were not read print empty.
inline std::string FormatAnswerLine(Answer const& answer)
{
    std::string line = "probe";
    line += " map=";
    if (answer.mapKnown && answer.reason == Reason::None)
        line += std::to_string(answer.mapId);
    line += " a=";
    line += answer.aKnown ? losq::FormatCoord(answer.a) : answer.aText;
    line += " floor_z=";
    if (answer.reason == Reason::None)
        line += answer.floorKnown ? FormatZ(answer.floorZ) : std::string("none");
    line += " liquid=";
    if (answer.reason == Reason::None && answer.liquidKnown)
        line += LiquidName(answer.liquid);
    if (answer.hasB)
    {
        line += " b=";
        line += answer.bKnown ? losq::FormatCoord(answer.b) : answer.bText;
        if (answer.reason == Reason::None && answer.pathKnown)
        {
            line += " path=";
            line += PathKindName(answer.path);
            line += " path_len=";
            line += FormatYards(answer.pathLen);
            line += " end=";
            line += losq::FormatCoord(answer.end);
            line += " end_gap=";
            line += FormatYards(answer.endGap);
            line += " points=";
            line += std::to_string(answer.points);
        }
    }
    if (answer.reason != Reason::None)
    {
        line += " reason=";
        line += ReasonCode(answer.reason);
    }
    return line;
}
}
}
