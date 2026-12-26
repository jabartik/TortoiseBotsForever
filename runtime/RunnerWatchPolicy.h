#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace TortoiseBots::RunnerWatch
{
using Id = std::uint64_t;

struct Point
{
    float x, y, z;
};

struct Enemy
{
    Id id;
    std::uint32_t entry;
    double healthPct;
    Point pos;
    bool fleeing;
};

using Deaths = std::map<Id, Point>;

struct Action
{
    Id target;
    Id member;
    bool slowed;
};

enum class End { Dead, Back, Fetched, Lost };

struct Report
{
    std::uint32_t entry = 0;
    double healthPct = 0;
    float distance = 0;
    std::uint32_t elapsedMs = 0;
    End end = End::Lost;
    std::size_t fetched = 0;
    bool guardOn = false;
    std::size_t slowed = 0;
    std::size_t heldBack = 0;
};

struct TrackedRunner
{
    Report report;
    Point pos{};
    std::uint32_t startMs = 0;
    std::uint32_t lastSeenMs = 0;
    std::optional<std::uint32_t> backSinceMs;
    bool wasFleeing = false;
    bool reported = false;
    std::set<Id> seenEnemies;
    std::set<Id> heldMembers;
};

using Watch = std::map<Id, TrackedRunner>;

inline float Distance(Point a, Point b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

inline std::vector<Report> Tick(Watch& watch, std::uint32_t nowMs, std::vector<Enemy> const& engaged,
    Deaths const& deaths, bool guardOn, std::vector<Action> const& actions)
{
    for (Enemy const& enemy : engaged)
    {
        if (!enemy.fleeing || enemy.healthPct >= 30 || watch.count(enemy.id))
            continue;
        TrackedRunner& runner = watch[enemy.id];
        runner.report.entry = enemy.entry;
        runner.report.healthPct = enemy.healthPct;
        runner.report.guardOn = guardOn;
        runner.pos = enemy.pos;
        runner.startMs = runner.lastSeenMs = nowMs;
        for (Enemy const& present : engaged)
            runner.seenEnemies.insert(present.id);
    }
    for (Action const& action : actions)
    {
        auto const it = watch.find(action.target);
        if (it == watch.end() || it->second.reported)
            continue;
        TrackedRunner& runner = it->second;
        if (action.slowed)
            ++runner.report.slowed;
        else if (runner.heldMembers.insert(action.member).second)
            ++runner.report.heldBack;
    }

    std::vector<Report> reports;
    for (auto it = watch.begin(); it != watch.end();)
    {
        Id const id = it->first;
        TrackedRunner& runner = it->second;
        auto const sample = std::find_if(engaged.begin(), engaged.end(),
            [id](Enemy const& enemy) { return enemy.id == id; });
        auto const death = deaths.find(id);
        bool const seen = sample != engaged.end();
        bool const dead = death != deaths.end();
        bool const fleeing = seen && sample->fleeing;
        if (seen)
            runner.lastSeenMs = nowMs;
        bool const lost = nowMs - runner.lastSeenMs >= 10000;
        if (runner.reported)
        {
            // A fetched pack ends the report while the same flight can still be going on.
            it = dead || lost || (seen && !fleeing) ? watch.erase(it) : std::next(it);
            continue;
        }

        if (seen || dead)
        {
            Point const pos = dead ? death->second : sample->pos;
            if (runner.wasFleeing)
                runner.report.distance += Distance(runner.pos, pos);
            runner.pos = pos;
        }
        runner.wasFleeing = fleeing;

        std::uint32_t const elapsed = nowMs - runner.startMs;
        bool joined = false;
        std::size_t fetched = 0;
        for (Enemy const& enemy : engaged)
        {
            if (!runner.seenEnemies.insert(enemy.id).second)
                continue;
            joined = true;
            if ((seen || dead) && elapsed <= 5000 && Distance(runner.pos, enemy.pos) <= 30)
                ++fetched;
        }
        if (!seen || fleeing)
            runner.backSinceMs.reset();
        else if (joined || !runner.backSinceMs)
            runner.backSinceMs = nowMs;
        bool const back = runner.backSinceMs && nowMs - *runner.backSinceMs >= 3000;

        if (!(fetched || dead || back || lost))
        {
            ++it;
            continue;
        }
        Report& report = runner.report;
        report.elapsedMs = elapsed;
        report.fetched = fetched;
        report.end = fetched ? End::Fetched : dead ? End::Dead : back ? End::Back : End::Lost;
        reports.push_back(report);
        if (fetched && !dead && fleeing)
        {
            runner.reported = true;
            ++it;
        }
        else
            it = watch.erase(it);
    }
    return reports;
}

inline std::string EventText(Report const& report)
{
    std::string outcome;
    switch (report.end)
    {
        case End::Dead: outcome = "dead"; break;
        case End::Back: outcome = "back"; break;
        case End::Fetched: outcome = "fetched " + std::to_string(report.fetched); break;
        case End::Lost: outcome = "lost"; break;
    }
    return "runner " + std::to_string(report.entry) + " at " + std::to_string(static_cast<unsigned>(report.healthPct)) +
        " %, ran " + std::to_string(std::lround(report.distance)) + " yd, " + std::to_string(report.elapsedMs / 1000) +
        " s, " + outcome + "; guard " + (report.guardOn ? "on" : "off") + ": slowed " + std::to_string(report.slowed) +
        ", held back " + std::to_string(report.heldBack);
}
}
