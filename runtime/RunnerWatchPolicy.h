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
#include <utility>
#include <vector>

namespace TortoiseBots::RunnerWatch
{
using Id = std::uint64_t;
using SlowAura = std::pair<Id, std::uint32_t>;

enum class RunnerNote { Slowed, EarlySlow, HeldBack, SlowRefused, FinishRefused };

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
    std::set<SlowAura> activeSlows = {};
};

using Deaths = std::map<Id, Point>;

struct Action
{
    Id target;
    Id member;
    RunnerNote kind;
    std::uint32_t spell = 0;
    std::string reason = {};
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
    std::size_t slowRefused = 0;
    std::size_t finishRefused = 0;
    std::string mainRefusal;
};

struct TrackedRunner
{
    Report report;
    Point pos{};
    std::uint32_t startMs = 0;
    std::uint32_t lastSeenMs = 0;
    std::optional<std::uint32_t> backSinceMs;
    std::optional<std::uint32_t> firstJoinMs;
    std::uint32_t lastJoinMs = 0;
    bool wasFleeing = false;
    bool reported = false;
    bool dead = false;
    std::set<Id> seenEnemies;
    std::set<Id> heldMembers;
    std::map<std::string, std::size_t> refusals;
};

struct Watch
{
    std::map<Id, TrackedRunner> runners;
    std::map<Id, std::set<SlowAura>> earlySlows;
    std::map<Id, std::map<std::string, std::size_t>> earlyRefusals;
};

inline float Distance(Point a, Point b)
{
    return std::hypot(a.x - b.x, a.y - b.y, a.z - b.z);
}

inline std::vector<Report> Tick(Watch& watch, std::uint32_t nowMs, std::vector<Enemy> const& engaged,
    Deaths const& deaths, bool guardOn, std::vector<Action> const& actions, bool readFight = true)
{
    std::map<Id, Enemy const*> started;
    for (Enemy const& enemy : engaged)
    {
        if (!enemy.fleeing || enemy.healthPct >= 30 || watch.runners.count(enemy.id))
            continue;
        TrackedRunner& runner = watch.runners[enemy.id];
        started.emplace(enemy.id, &enemy);
        if (auto early = watch.earlySlows.extract(enemy.id); !early.empty())
            for (SlowAura const& slow : early.mapped())
                runner.report.slowed += enemy.activeSlows.count(slow);
        if (auto early = watch.earlyRefusals.extract(enemy.id); !early.empty())
        {
            runner.refusals = std::move(early.mapped());
            for (auto const& refusal : runner.refusals)
                runner.report.slowRefused += refusal.second;
        }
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
        auto const it = watch.runners.find(action.target);
        if (it == watch.runners.end())
        {
            if (action.kind == RunnerNote::EarlySlow && action.spell)
                watch.earlySlows[action.target].emplace(action.member, action.spell);
            else if (action.kind == RunnerNote::SlowRefused)
                ++watch.earlyRefusals[action.target][action.reason];
            continue;
        }
        if (it->second.reported)
            continue;
        TrackedRunner& runner = it->second;
        switch (action.kind)
        {
            case RunnerNote::Slowed: ++runner.report.slowed; break;
            case RunnerNote::EarlySlow:
                if (auto const start = started.find(action.target); start != started.end())
                {
                    SlowAura const slow{action.member, action.spell};
                    if (start->second->activeSlows.count(slow))
                        ++runner.report.slowed;
                }
                else
                    ++runner.report.slowed;
                break;
            case RunnerNote::HeldBack:
                if (runner.heldMembers.insert(action.member).second)
                    ++runner.report.heldBack;
                break;
            case RunnerNote::SlowRefused:
            case RunnerNote::FinishRefused:
                if (action.kind == RunnerNote::SlowRefused)
                    ++runner.report.slowRefused;
                else
                    ++runner.report.finishRefused;
                ++runner.refusals[action.reason];
                break;
        }
    }
    auto const clearEarlyNotes = [&](auto& notes)
    {
        for (auto it = notes.begin(); it != notes.end();)
        {
            Id const id = it->first;
            bool const left = readFight && std::none_of(engaged.begin(), engaged.end(),
                [id](Enemy const& enemy) { return enemy.id == id; });
            it = left || deaths.count(id) ? notes.erase(it) : std::next(it);
        }
    };
    clearEarlyNotes(watch.earlySlows);
    clearEarlyNotes(watch.earlyRefusals);

    std::vector<Report> reports;
    for (auto it = watch.runners.begin(); it != watch.runners.end();)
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
        if (!runner.dead && (seen || dead))
        {
            Point const pos = dead ? death->second : sample->pos;
            if (runner.wasFleeing)
                runner.report.distance += Distance(runner.pos, pos);
            runner.pos = pos;
        }
        runner.wasFleeing = fleeing;
        runner.dead = runner.dead || dead;

        std::uint32_t const elapsed = nowMs - runner.startMs;
        bool const fetchComplete = runner.firstJoinMs &&
            (nowMs - runner.lastJoinMs >= 1000 || nowMs - *runner.firstJoinMs >= 3000);
        bool joined = false;
        std::size_t fetched = 0;
        for (Enemy const& enemy : engaged)
        {
            if (!runner.seenEnemies.insert(enemy.id).second)
                continue;
            joined = true;
            if (!runner.reported && !fetchComplete && (seen || runner.dead) && elapsed <= 5000 &&
                Distance(runner.pos, enemy.pos) <= 30)
                ++fetched;
        }
        if (fetched)
        {
            if (!runner.firstJoinMs)
                runner.firstJoinMs = nowMs;
            runner.lastJoinMs = nowMs;
            runner.report.fetched += fetched;
        }
        if (!seen || fleeing)
            runner.backSinceMs.reset();
        else if (joined || !runner.backSinceMs)
            runner.backSinceMs = nowMs;
        bool const back = runner.backSinceMs && nowMs - *runner.backSinceMs >= 3000;
        if (runner.reported)
        {
            it = runner.dead || lost || back ? watch.runners.erase(it) : std::next(it);
            continue;
        }

        bool const finished = runner.firstJoinMs ? fetchComplete : runner.dead || back || lost;
        if (!finished)
        {
            ++it;
            continue;
        }
        Report& report = runner.report;
        report.elapsedMs = elapsed;
        report.end = fetchComplete ? End::Fetched : runner.dead ? End::Dead : back ? End::Back : End::Lost;
        std::size_t most = 0;
        for (auto const& [reason, count] : runner.refusals)
            if (count > most)
            {
                most = count;
                report.mainRefusal = reason;
            }
        reports.push_back(report);
        if (fetchComplete && !runner.dead && !lost && !back)
        {
            runner.reported = true;
            ++it;
        }
        else
            it = watch.runners.erase(it);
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
        ", held back " + std::to_string(report.heldBack) +
        ", refused slows " + std::to_string(report.slowRefused) +
        ", refused finishes " + std::to_string(report.finishRefused) +
        (report.mainRefusal.empty() ? "" : ", main refusal: " + report.mainRefusal);
}
}
