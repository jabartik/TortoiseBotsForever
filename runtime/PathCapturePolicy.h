#pragma once

// The dashboard's view of where bots are trying to walk (TortoiseBots.Dashboard.PathCapture). Read only: what it gets is
// what a bot's movement memory and its spline already hold; it asks for no path and changes no movement. A bot's record is
// sent when it changes: a new path, a request that found none, a stall, and moving again. Pure code, no core headers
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
// The core's PathType bits (MoveTo2 keeps its own route's type in the movement memory).
inline constexpr uint32_t kTypeIncomplete = 0x04;
inline constexpr uint32_t kTypeNoPath = 0x08;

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
};

struct Record
{
    uint64_t guid = 0;
    uint32_t requests = 0;      // move requests counted since this run or fight began to be watched
    char const* reach = "";     // reached | partial | none | "" when not known
    std::vector<Point> points;  // at most kMaxPoints; the last is the farthest the path reaches
    uint64_t progressMs = 0;    // when the bot last moved on
    bool stalled = false;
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

class Tracker
{
public:
    // True when `out` holds something new to send.
    bool Observe(uint64_t guid, uint64_t nowMs, Sample const& s, Record& out)
    {
        auto const found = m_bots.find(guid);
        bool const first = found == m_bots.end();
        State& st = first ? m_bots[guid] : found->second;
        bool const asked = !first && s.tries != st.tries;
        // The movement memory can be cleared (its count starts again): what it shows now is what was asked since.
        uint32_t const added = first ? 0 : s.tries >= st.tries ? s.tries - st.tries : s.tries;
        st.tries = s.tries;
        bool changed = false;
        bool const newSpline = s.splineId && s.splineId != st.splineId && !s.path.empty();
        std::string const reach = ReachOf(s);
        // A request that found nothing launches no spline.
        bool const nothing = !newSpline && (first || asked) && reach == "none";
        if (newSpline || nothing)
        {
            // Only a move the module asked for counts its requests in; another spline (a chase, a knock) does not.
            st.requests += first ? 1 : added;
            if (newSpline)
                st.splineId = s.splineId;
            changed = newSpline || st.reach != "none" || st.stalled;
            st.reach = reach;
            st.points = newSpline ? Thin(s.path) : std::vector<Point>();
            st.lastPos = s.pos;
            st.progressMs = nowMs;
            st.stalled = false;
        }
        else
        {
            st.requests += added;
            if (Distance2d(s.pos, st.lastPos) > kProgressYd * kProgressYd)
            {
                st.lastPos = s.pos;
                st.progressMs = nowMs;
                changed = st.stalled;
                st.stalled = false;
            }
            else if (!st.stalled && s.alive && !st.points.empty() && nowMs - st.progressMs >= kStallAfterMs &&
                Distance2d(s.pos, st.points.back()) > kArrivedYd * kArrivedYd)
                changed = st.stalled = true;
        }
        if (!changed)
            return false;
        out.guid = guid;
        out.requests = st.requests;
        out.reach = st.reach == "reached" ? "reached" : st.reach == "partial" ? "partial" : st.reach == "none" ? "none" : "";
        out.points = st.points;
        out.progressMs = st.progressMs;
        out.stalled = st.stalled;
        st.sent = true;
        return true;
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
        uint32_t tries = 0;
        uint32_t requests = 0;
        uint32_t splineId = 0;
        std::string reach;
        std::vector<Point> points;
        Point lastPos;
        uint64_t progressMs = 0;
        bool stalled = false;
        bool sent = false;
    };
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
        out += "]}";
    }
    return out + "]}";
}
}
