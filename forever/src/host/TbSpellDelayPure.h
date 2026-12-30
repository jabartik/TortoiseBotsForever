// S2: how much a pushback the core reported on the bot's own cast bar (SMSG_SPELL_DELAYED) adds to the engine's wait. Core-free, so a unit
// test proves it (forever/tools/test_spell_delay.cpp); TbEngineBrain::DeliverCastResult asks it before it lengthens the wait.
#pragma once

#include <cctype>
#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace sd
{
// The legacy packet case (PlayerbotAIPackets.cpp:202-217) added the reported delay to the engine's internal update when it was at most
// 1000 ms and ignored anything above; 0 adds nothing. A negative or out-of-range value adds nothing too: an unknown delay never shortens
// the wait the engine keeps for a cast bar, and the bar itself keeps its core length either way.
inline uint32_t PushbackExtraMs(int64_t delayMs)
{
    return delayMs >= 1 && delayMs <= 1000 ? uint32_t(delayMs) : 0U;
}

// What the engine waits after a cast of its own ended badly (the async SMSG_CAST_FAILED / SMSG_SPELL_FAILURE): the rest of the global
// cooldown, or the react delay when the cooldown is spent. The same rule as PlayerbotAI::SpellInterrupted (PlayerbotAI.cpp:3172-3194), but
// on a millisecond clock: the legacy one counts whole wall seconds (time(0)) and does nothing when the failure lands in the second the
// cast started, which leaves the engine waiting out the whole bar. Wrap-safe (getMSTime wraps at 2^32 ms).
inline uint32_t FailureWaitMs(uint32_t startMs, uint32_t nowMs, int32_t globalCooldownMs, uint32_t reactDelayMs)
{
    uint32_t const spentMs = nowMs - startMs;
    uint32_t const gcd = globalCooldownMs > 0 ? uint32_t(globalCooldownMs) : 0U;
    return spentMs < gcd ? gcd - spentMs : reactDelayMs;
}

// TortoiseBots.Run.CastPushbackBound: 0 keeps today's behaviour (no bound); otherwise "<count>,<seconds>" (a comma or
// spaces between two positive integers) bounds a cast: once it has been pushed back more than `maxCount` times or by
// more than `maxExtraSec` seconds beyond its base cast time, the host cancels it so the AI can act normally again.
struct PushbackBound
{
    bool on = false;
    uint32_t maxCount = 0;
    uint32_t maxExtraSec = 0;
};

struct ParsedPushbackBound
{
    bool ok = false;
    PushbackBound bound;
};

inline bool ParsePositiveField(std::size_t& pos, std::string const& text, uint32_t limit, uint32_t& out)
{
    std::size_t const start = pos;
    uint64_t value = 0;
    while (pos < text.size() && text[pos] >= '0' && text[pos] <= '9')
    {
        value = value * 10 + uint64_t(text[pos] - '0');
        if (value > limit)
            return false;
        ++pos;
    }
    if (pos == start || value == 0)
        return false;
    out = static_cast<uint32_t>(value);
    return true;
}

inline ParsedPushbackBound ParsePushbackBound(std::string const& text)
{
    ParsedPushbackBound parsed;
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])))
        ++begin;
    while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
        --end;
    std::string trimmed = text.substr(begin, end - begin);
    if (trimmed.empty())
        return parsed;
    if (trimmed == "0")
    {
        parsed.ok = true;
        return parsed;
    }
    std::size_t pos = 0;
    uint32_t count = 0;
    uint32_t seconds = 0;
    if (!ParsePositiveField(pos, trimmed, 1000000, count))
        return parsed;
    bool separated = false;
    while (pos < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[pos])))
    {
        separated = true;
        ++pos;
    }
    if (pos < trimmed.size() && trimmed[pos] == ',')
    {
        separated = true;
        ++pos;
        while (pos < trimmed.size() && std::isspace(static_cast<unsigned char>(trimmed[pos])))
            ++pos;
    }
    if (!separated || !ParsePositiveField(pos, trimmed, 86400, seconds) || pos != trimmed.size())
        return parsed;
    parsed.ok = true;
    parsed.bound.on = true;
    parsed.bound.maxCount = count;
    parsed.bound.maxExtraSec = seconds;
    return parsed;
}

// True when the key is on and this cast has passed either bound: more than maxCount pushbacks, or more than
// maxExtraSec seconds of pushback beyond its base cast time (extraMs is the sum of the applied pushback delays).
inline bool PushbackBoundReached(PushbackBound const& bound, uint32_t pushbackCount, uint64_t extraMs)
{
    if (!bound.on)
        return false;
    return pushbackCount > bound.maxCount || extraMs > static_cast<uint64_t>(bound.maxExtraSec) * 1000ull;
}

// One core cast instance: the cast id, so a replacement cast of the same spell starts with clean counters.
struct PushbackCastKey
{
    uint64_t lo = 0;
    uint64_t hi = 0;

    bool Empty() const { return lo == 0 && hi == 0; }
    bool operator==(PushbackCastKey const& other) const { return lo == other.lo && hi == other.hi; }
};

// Pushback counters owned by the live cast instance. SyncCast returns true when the live cast changed (new bar);
// NoteDelay returns false when there is no live cast (a delay whose bar is already gone is not counted).
struct PushbackTracker
{
    bool haveCast = false;
    PushbackCastKey cast;
    uint32_t count = 0;
    uint64_t extraMs = 0;

    bool SyncCast(PushbackCastKey const& key)
    {
        if (key.Empty())
        {
            haveCast = false;
            cast = PushbackCastKey{};
            count = 0;
            extraMs = 0;
            return false;
        }
        if (haveCast && cast == key)
            return false;
        haveCast = true;
        cast = key;
        count = 0;
        extraMs = 0;
        return true;
    }

    bool Tracks(PushbackCastKey const& key) const { return haveCast && cast == key; }

    bool NoteDelay(uint32_t extra)
    {
        if (!haveCast)
            return false;
        if (extra)
        {
            ++count;
            extraMs = extraMs > 0xFFFFFFFFull - extra ? 0xFFFFFFFFull : extraMs + extra;
        }
        return true;
    }

    void Reset()
    {
        haveCast = false;
        cast = PushbackCastKey{};
        count = 0;
        extraMs = 0;
    }
};

// True when a failed-cast result belongs to the cast the bound just cancelled, so the cancellation's own failure
// cannot clear a replacement cast of the same spell.
inline bool IsCancelledCastFailure(uint64_t failureLo, uint64_t failureHi, uint64_t cancelledLo, uint64_t cancelledHi)
{
    if (cancelledLo == 0 && cancelledHi == 0)
        return false;
    return failureLo == cancelledLo && failureHi == cancelledHi;
}
}
}
