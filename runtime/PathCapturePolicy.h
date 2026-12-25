#pragma once

// The dashboard's view of where bots are trying to walk (TortoiseBots.Dashboard.PathCapture). Read only: what it gets is
// what a bot's movement memory and its spline already hold; it asks for no path and changes no movement. A bot's record is
// sent when it changes: a new path, a request that found none, a stall, moving again, and the walk being over (an empty
// record, which takes the path back). Pure code, no core headers
// (tools/test_path_capture_policy.cpp).

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace TortoiseBots::PathCapture
{
inline constexpr size_t kMaxPoints = 32;
inline constexpr size_t kMaxRecords = 40;      // one datagram: the largest raid
inline constexpr uint64_t kStallAfterMs = 3000;
inline constexpr float kProgressYd = 1.0f;
inline constexpr float kArrivedYd = 3.0f;
// The long clock, for a bot whose casts keep starting the short one again: this long on one spot, still asking
// (a request no older than kStuckAskMs) for a place farther than kStuckAwayYd.
inline constexpr uint64_t kStuckAfterMs = 30000;
inline constexpr uint64_t kStuckAskMs = 10000;
inline constexpr float kStuckAwayYd = 5.0f;
inline constexpr float kOnPathYd = 8.0f;       // farther from a finished path than this: it was not walked here (a teleport)
// The core's PathType bits (MoveTo2 keeps its own route's type in the movement memory).
inline constexpr uint32_t kTypeIncomplete = 0x04;
inline constexpr uint32_t kTypeNoPath = 0x08;
// MoveFailReason values for deliberate holds (mirrors LastMovementValue.h; static_asserted in TbCmdFeeds.cpp).
inline constexpr uint32_t kFailCantMove = 2;
inline constexpr uint32_t kFailSupportWalkPack = 16;
inline constexpr uint32_t kFailStandLeash = 17;
inline constexpr uint32_t kFailExitLatch = 18;

inline bool IsHeldFailReason(uint32_t reason)
{
    return reason == kFailCantMove || reason == kFailSupportWalkPack ||
        reason == kFailStandLeash || reason == kFailExitLatch;
}

struct Point
{
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

// What is read off one bot at one report.
struct Sample
{
    Point pos;
    bool alive = true;
    uint32_t tries = 0;        // the movement memory's count of move requests
    uint32_t pathType = 0;     // the path type of the newest request, 0 = not recorded
    bool failedNoPath = false; // the newest request ended for want of a path
    bool ownSpline = false;    // the running spline is the one the newest request launched
    uint32_t splineId = 0;     // 0 = no spline
    std::vector<Point> path;   // the running (or last) spline's points
    bool finished = false;     // no spline is walking the bot: none, stopped, arrived or interrupted
    bool casting = false;      // a spell is being cast or channelled
    bool arrived = false;      // the newest request was refused because the bot is already there
    bool held = false;         // held on purpose (stand leash, rooted, stunned, a hold of the run)
    uint32_t map = 0;
    bool wanted = false;       // `to` is what the newest request asked for, and belongs to the running spline or was refused
    Point to;
};

struct Record
{
    uint64_t guid = 0;
    uint32_t requests = 0;      // move requests counted since this run or fight began to be watched
    char const* reach = "";     // reached | partial | none | "" when not known
    std::vector<Point> points;  // at most kMaxPoints; the last is the farthest the path reaches
    uint64_t progressMs = 0;    // when the bot last moved on
    bool stalled = false;
    bool hasTo = false;         // the destination asked for is known
    Point to;
};

inline float Distance2d(Point const& a, Point const& b)
{
    float const dx = a.x - b.x, dy = a.y - b.y;
    return dx * dx + dy * dy;
}

// At most kMaxPoints of a path, evenly picked, the first and the last among them.
inline std::vector<Point> Thin(std::vector<Point> const& path)
{
    if (path.size() <= kMaxPoints)
        return path;
    std::vector<Point> out;
    out.reserve(kMaxPoints);
    for (size_t i = 0; i < kMaxPoints; ++i)
        out.push_back(path[i * (path.size() - 1) / (kMaxPoints - 1)]);
    return out;
}

inline char const* ReachOf(Sample const& s)
{
    if (s.failedNoPath || (s.pathType & kTypeNoPath))
        return "none";
    if (!s.ownSpline || !s.pathType)
        return "";
    return (s.pathType & kTypeIncomplete) ? "partial" : "reached";
}

// Whether the bot stands on or beside the path (2d, any of its legs); an empty path is nowhere to be off.
inline bool OnPath(Point const& at, std::vector<Point> const& path)
{
    if (path.empty())
        return true;
    if (path.size() == 1)
        return Distance2d(at, path.front()) <= kOnPathYd * kOnPathYd;
    for (size_t i = 1; i < path.size(); ++i)
    {
        Point const& a = path[i - 1];
        float const dx = path[i].x - a.x, dy = path[i].y - a.y;
        float const len = dx * dx + dy * dy;
        float const t = len > 0.0f ? std::clamp(((at.x - a.x) * dx + (at.y - a.y) * dy) / len, 0.0f, 1.0f) : 0.0f;
        if (Distance2d(at, Point{a.x + t * dx, a.y + t * dy, at.z}) <= kOnPathYd * kOnPathYd)
            return true;
    }
    return false;
}

class Tracker
{
public:
    // True when `out` holds something new to send.
    bool Observe(uint64_t guid, uint64_t nowMs, Sample const& s, Record& out)
    {
        auto const found = m_bots.find(guid);
        bool const first = found == m_bots.end();
        State& st = first ? m_bots[guid] : found->second;
        bool const running = s.splineId && !s.finished;
        // Another map: whatever was seen belongs to the map left behind.
        if (!first && st.map != s.map)
        {
            bool const shown = st.Shown();
            st.points.clear();
            st.reach.clear();
            st.hasTo = false;
            st.map = s.map;
            st.tries = s.tries;
            st.splineId = running ? 0 : s.splineId;
            st.lastPos = s.pos;
            st.progressMs = nowMs;
            st.asks = 0;
            st.stalled = false;
            st.StartSpot(s.pos, nowMs);
            return shown && Fill(guid, st, out);
        }
        // A bot held on purpose or casting is not stuck: the stall clock starts again when that ends.
        if (!first && (s.held || s.casting))
        {
            st.progressMs = nowMs;
            st.asks = 0;
        }
        // The movement memory can be cleared (its count starts again): what it shows now is what was asked since.
        uint32_t const added = first ? 0 : s.tries >= st.tries ? s.tries - st.tries : s.tries;
        bool const asked = added && !s.arrived && !s.held;
        st.tries = s.tries;
        st.map = s.map;
        // A finished spline is a path only when a request has just launched it and the bot stands on it: an old one, or one a
        // teleport interrupted, is not.
        bool const newSpline = s.splineId && s.splineId != st.splineId && !s.path.empty() &&
            (running || (asked && OnPath(s.pos, s.path)));
        if (!newSpline && s.splineId && !running)
            st.splineId = s.splineId;
        std::string const reach = ReachOf(s);
        // Since when the bot is on this spot, casting or not; a hold, death, being there or moving on starts it again.
        if (first || s.held || !s.alive || s.arrived || Distance2d(s.pos, st.spot) > kProgressYd * kProgressYd)
            st.StartSpot(s.pos, nowMs);
        if (s.wanted)
        {
            st.spotWanted = true;
            st.spotTo = s.to;
        }
        if (asked)
            st.spotAskMs = nowMs;
        bool const stuck = st.spotWanted && st.spotAskMs && nowMs - st.spotAskMs <= kStuckAskMs &&
            nowMs - st.spotMs >= kStuckAfterMs && Distance2d(s.pos, st.spotTo) > kStuckAwayYd * kStuckAwayYd;
        // A destination stands while its walk runs, or while the request for it is still being made.
        bool const wanted = stuck || (s.wanted && (running || (asked && !s.casting)));
        Point const to = stuck ? st.spotTo : s.to;
        // A request that found nothing launches no spline.
        bool const nothing = !newSpline && asked && reach == "none";
        bool const wasShown = st.Shown();
        bool const moved = first || Distance2d(s.pos, st.lastPos) > kProgressYd * kProgressYd;
        bool changed = false;
        if (newSpline || nothing)
        {
            // Only a move the module asked for counts its requests in; another spline (a chase, a knock) does not.
            st.requests += first ? 1 : added;
            if (newSpline)
                st.splineId = s.splineId;
            bool const prevStalled = st.stalled;
            bool const resetClock = moved || !wasShown || (nothing && st.reach != "none");
            changed = newSpline || st.reach != reach;
            st.reach = reach;
            st.points = newSpline ? Thin(s.path) : std::vector<Point>();
            if (resetClock)
            {
                st.lastPos = s.pos;
                st.progressMs = nowMs;
                st.asks = 0;
                st.stalled = false;
            }
            else
            {
                st.asks = asked ? st.asks + 1 : 0;
                if (!s.alive || s.casting || s.held || (!st.points.empty() && Distance2d(s.pos, st.points.back()) <= kArrivedYd * kArrivedYd))
                    st.stalled = false;
                else if (!st.stalled && (running || st.asks >= 2) && nowMs - st.progressMs >= kStallAfterMs)
                    st.stalled = true;
            }
            changed = changed || st.stalled != prevStalled;
        }
        else
        {
            st.requests += added;
            // The walk is over and nothing asks for another (stopped, cast, arrived, teleported): no old path is shown.
            if (!running && wasShown && (!asked || s.casting || !OnPath(s.pos, st.points)))
            {
                st.points.clear();
                st.reach.clear();
                st.hasTo = false;
                st.lastPos = s.pos;
                st.progressMs = nowMs;
                st.asks = 0;
                st.stalled = false;
                changed = true;
            }
            else if (moved)
            {
                st.lastPos = s.pos;
                st.progressMs = nowMs;
                st.asks = 0;
                changed = st.stalled;
                st.stalled = false;
            }
            else
            {
                if (!wasShown && st.asks == 0 && asked)
                    st.progressMs = nowMs;
                // A stall is a bot that should be moving: a spline walks it, or requests keep coming report after report.
                st.asks = asked ? st.asks + 1 : 0;
                if (st.stalled && (!s.alive || s.casting || s.held))
                {
                    st.stalled = false;
                    changed = true;
                }
                else if (!st.stalled && (running || st.asks >= 2) && s.alive && !s.casting && !s.held &&
                    nowMs - st.progressMs >= kStallAfterMs &&
                    (st.points.empty() || Distance2d(s.pos, st.points.back()) > kArrivedYd * kArrivedYd))
                    changed = st.stalled = true;
            }
        }
        // Stuck outranks the casts in between: marked, with the time it has stood.
        if (stuck)
        {
            changed = changed || !st.stalled;
            st.stalled = true;
            st.progressMs = st.spotMs;
        }
        if (wanted != st.hasTo || (wanted && Distance2d(to, st.to) > kProgressYd * kProgressYd))
        {
            st.hasTo = wanted;
            if (wanted)
                st.to = to;
            changed = true;
        }
        return changed && Fill(guid, st, out);
    }

    // The bot is in no run and no fight: forgotten. True when a record of it was sent, which an empty record (no points,
    // no verdict) then takes back.
    bool Drop(uint64_t guid)
    {
        auto const found = m_bots.find(guid);
        if (found == m_bots.end())
            return false;
        bool const sent = found->second.sent;
        m_bots.erase(found);
        return sent;
    }

    void Keep(std::unordered_set<uint64_t> const& guids)
    {
        for (auto it = m_bots.begin(); it != m_bots.end();)
            it = guids.count(it->first) ? std::next(it) : m_bots.erase(it);
    }

    void Clear() { m_bots.clear(); }
    size_t Size() const { return m_bots.size(); }

private:
    struct State
    {
        bool Shown() const { return !points.empty() || !reach.empty() || hasTo || stalled; }
        void StartSpot(Point const& at, uint64_t nowMs)
        {
            spot = at;
            spotMs = nowMs;
            spotAskMs = 0;
            spotWanted = false;
        }

        uint32_t tries = 0;
        uint32_t requests = 0;
        uint32_t splineId = 0;
        std::string reach;
        std::vector<Point> points;
        Point lastPos;
        uint64_t progressMs = 0;
        uint32_t asks = 0;   // reports in a row with a new request and no progress
        uint32_t map = 0;
        bool stalled = false;
        bool sent = false;
        bool hasTo = false;
        Point to;
        Point spot;            // the long clock: where, since when, and what was last asked for from there
        uint64_t spotMs = 0;
        uint64_t spotAskMs = 0;
        bool spotWanted = false;
        Point spotTo;
    };
    // Copies the record out; one with no points and no verdict takes the bot's record back.
    static bool Fill(uint64_t guid, State& st, Record& out)
    {
        out.guid = guid;
        out.requests = st.requests;
        out.reach = st.reach == "reached" ? "reached" : st.reach == "partial" ? "partial" : st.reach == "none" ? "none" : "";
        out.points = st.points;
        out.progressMs = st.progressMs;
        out.stalled = st.stalled;
        out.hasTo = st.hasTo;
        out.to = st.to;
        st.sent = st.Shown();
        return true;
    }
    std::unordered_map<uint64_t, State> m_bots;
};

inline std::string Escape(std::string const& in)
{
    std::string out;
    for (char const c : in)
    {
        if (c == '"' || c == '\\')
            out += '\\';
        if (static_cast<unsigned char>(c) >= 0x20)
            out += c;
    }
    return out;
}

// The BOT_PATHS datagram of one commander binding. stall_ms (only while stalled) is how long the bot has stood.
inline std::string BuildPayload(int protocolVersion, uint64_t session, uint64_t seq, int64_t ts, int64_t tsMs,
    std::string const& commander, uint32_t commanderGuid, std::vector<Record> const& records)
{
    std::string out = "{\"v\":" + std::to_string(protocolVersion) + ",\"fmt\":1,\"session\":" + std::to_string(session) +
        ",\"seq\":" + std::to_string(seq) + ",\"ts\":" + std::to_string(ts) + ",\"ts_ms\":" + std::to_string(tsMs) +
        ",\"type\":\"BOT_PATHS\",\"commander\":\"" + Escape(commander) + "\",\"commander_guid\":" +
        std::to_string(commanderGuid) + ",\"paths\":[";
    size_t const count = std::min(records.size(), kMaxRecords);
    for (size_t i = 0; i < count; ++i)
    {
        Record const& r = records[i];
        out += i ? ",{\"g\":" : "{\"g\":";
        out += std::to_string(r.guid) + ",\"n\":" + std::to_string(r.requests);
        if (*r.reach)
            out += std::string(",\"st\":\"") + r.reach + "\"";
        if (r.stalled)
            out += ",\"stall_ms\":" + std::to_string(uint64_t(tsMs) > r.progressMs ? uint64_t(tsMs) - r.progressMs : 0);
        out += ",\"p\":[";
        for (size_t p = 0; p < r.points.size() && p < kMaxPoints; ++p)
        {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "%s[%.1f,%.1f,%.1f]", p ? "," : "", r.points[p].x, r.points[p].y, r.points[p].z);
            out += buf;
        }
        out += "]";
        if (r.hasTo)
        {
            char buf[80];
            std::snprintf(buf, sizeof(buf), ",\"to\":[%.1f,%.1f,%.1f]", r.to.x, r.to.y, r.to.z);
            out += buf;
        }
        out += "}";
    }
    return out + "]}";
}
}
