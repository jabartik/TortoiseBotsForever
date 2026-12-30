// #1265 v1 (forever/docs/... spec-1265-self-adjust): the run answers three pauses itself without touching a plan row:
//   rest-retry    the rest row reached its cap: wait while paused for the party's lines (98 % health, 95 % healer mana,
//                 all alive and out of combat), at most 180 s, then replan from the same step; over 180 s the pause stands.
//   fight-over    a body-join pause with the fight over: 5 s out of combat and 0 dead, then replan from the same step.
//   kill-help     a pause naming one unit of the paused row that blocks it: kill exactly that unit (prekill's kill, no
//                 loot or XP) and replan from the same step; refused for a boss step, a boss or encounter member, a unit
//                 in combat or dead or missing or over 80 yd away or on another map, a dead or fighting party, a
//                 player-led run and a raid.
// Plain data in, plain data out: no core type, so forever/tools/test_run_self_adjust.cpp runs it standalone.
//
// Bounds (constants below): per step at most 2 remedies, at most 1 of each of rest-retry and fight-over, at most 2 kills;
// per run at most caps.maxPerRun remedies (TortoiseBots.Run.SelfAdjustMaxPerRun, default 6) of which at most
// caps.maxKills kills (TortoiseBots.Run.SelfAdjustMaxKills, default 3). A spent budget leaves the pause standing and
// names it in the refusal (`self-adjust budget spent (k of n)`). The key TortoiseBots.Run.SelfAdjust is the mode:
// 0 off (silent), 1 on, 2 dry (the decision is logged, nothing is counted or acted on).
// Never: edit, skip or delete a row; kill a boss or encounter member; replan from any step other than the paused one;
// act while anyone is in combat; act in a raid or player-led run. Every other pause (no AdjustAsk) is silent.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>
#include <utility>

namespace TortoiseBots
{
namespace run
{
namespace selfadjust
{
constexpr std::uint8_t kModeOff = 0;
constexpr std::uint8_t kModeOn = 1;
constexpr std::uint8_t kModeDry = 2;

constexpr std::uint32_t kMaxRemediesPerStep = 2;
constexpr std::uint32_t kMaxRestRetryPerStep = 1;
constexpr std::uint32_t kMaxFightOverPerStep = 1;
constexpr std::uint32_t kMaxKillsPerStep = 2;
constexpr std::uint32_t kDefaultMaxPerRun = 6;
constexpr std::uint32_t kDefaultMaxKills = 3;

constexpr std::uint64_t kRestRetryMaxWaitMs = 180000;
constexpr float kRestRetryHealthPct = 98.0f;
constexpr float kRestRetryHealerManaPct = 95.0f;
constexpr std::uint64_t kFightOverQuietMs = 5000;
constexpr float kKillMaxYd = 80.0f;

enum class AdjustKind
{
    None = 0,
    RestRetry,
    FightOver,
    KillHelp
};

enum class Action
{
    None = 0,
    Wait,
    Replan,
    KillThenReplan
};

struct AdjustAsk
{
    AdjustKind kind = AdjustKind::None;
    std::uint64_t guid = 0;
    std::uint32_t entry = 0;
    std::size_t step = 0;
};

inline char const* KindName(AdjustKind kind)
{
    switch (kind)
    {
        case AdjustKind::RestRetry: return "rest-retry";
        case AdjustKind::FightOver: return "fight-over";
        case AdjustKind::KillHelp: return "kill-help";
        default: return "";
    }
}

struct PerStep
{
    std::uint32_t total = 0;       // remedies granted on `State::step`
    std::uint32_t restRetry = 0;
    std::uint32_t fightOver = 0;
    std::uint32_t kills = 0;
};

struct State
{
    std::uint64_t step = ~std::uint64_t(0); // the plan step the per-step counts and waits are for
    PerStep perStep;
    std::uint32_t runCount = 0;    // remedies granted in the whole run (a new step never resets this)
    std::uint32_t runKills = 0;
    std::uint64_t waitMs = 0;      // rest-retry's wait clock
    std::uint64_t quietMs = 0;     // fight-over's out-of-combat, no-dead clock
};

struct UnitObs
{
    bool found = false;
    bool alive = false;
    bool inCombat = false;
    bool boss = false;
    bool encounter = false;
    float yd = 0.0f;               // distance from the lead bot, when sameMap
    bool sameMap = false;
};

struct Caps
{
    std::uint32_t maxPerRun = kDefaultMaxPerRun; // TortoiseBots.Run.SelfAdjustMaxPerRun
    std::uint32_t maxKills = kDefaultMaxKills;   // TortoiseBots.Run.SelfAdjustMaxKills
};

// What the decision reads: the key mode, the policy's ask, the party's readings, the named unit (kill-help) and the
// paused step's kind.
struct Obs
{
    std::uint8_t mode = kModeOff;  // 0 off, 1 on, 2 dry (TortoiseBots.Run.SelfAdjust)
    AdjustAsk ask{};
    bool playerLed = false;
    bool raid = false;
    bool partyDead = false;        // at least one member is dead
    bool partyInCombat = false;    // at least one member is in combat
    float healthMin = 0.0f;        // lowest member health percent
    float healerMana = 0.0f;       // healer mana percent
    UnitObs unit{};
    bool stepIsBoss = false;       // the paused step is a boss row
    Caps caps{};
};

struct Decision
{
    Action action = Action::None;
    std::string why;               // the event text: set for every non-None ask (empty only for key off or a None ask)
    bool counted = false;          // this decision spent a budget count
    bool help = false;             // kill-help: counts as one HELP
};

namespace detail
{
inline std::uint64_t AddCapped(std::uint64_t current, std::uint32_t dt, std::uint64_t cap)
{
    if (current >= cap)
        return cap;
    std::uint64_t const add = std::min<std::uint64_t>(dt, cap - current);
    return current + add;
}

inline std::string Pct(float value)
{
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.1f", double(value));
    return buf;
}

inline Decision Refuse(std::string why)
{
    Decision d;
    d.why = std::move(why);
    return d;
}

inline Decision BudgetRefusal(std::uint32_t spent, std::uint32_t cap)
{
    return Refuse("self-adjust budget spent (" + std::to_string(spent) + " of " + std::to_string(cap) +
        "): the pause stands");
}

inline void ResetForStep(State& s, std::size_t step)
{
    if (s.step == step)
        return;
    s.step = step;
    s.perStep = PerStep{};
    s.waitMs = 0;
    s.quietMs = 0;
}

inline Decision RestRetry(State& s, Obs const& o, std::uint32_t dt)
{
    if (s.perStep.total >= kMaxRemediesPerStep)
        return BudgetRefusal(s.perStep.total, kMaxRemediesPerStep);
    if (s.perStep.restRetry >= kMaxRestRetryPerStep)
        return BudgetRefusal(s.perStep.restRetry, kMaxRestRetryPerStep);
    if (s.runCount >= o.caps.maxPerRun)
        return BudgetRefusal(s.runCount, o.caps.maxPerRun);

    // One millisecond past the bound is the expired mark: once the pause stood at 180 s it stays refused even if the
    // party reaches its lines on a later tick.
    constexpr std::uint64_t kExpiredMs = kRestRetryMaxWaitMs + 1;
    s.waitMs = AddCapped(s.waitMs, dt, kExpiredMs);
    if (s.waitMs >= kExpiredMs)
        return Refuse("rest-retry: the party is still short after " + std::to_string(kRestRetryMaxWaitMs / 1000) +
            " s (health " + Pct(o.healthMin) + " %, healer mana " + Pct(o.healerMana) + " %): the pause stands");

    bool const lines = !o.partyDead && !o.partyInCombat && o.healthMin >= kRestRetryHealthPct &&
        o.healerMana >= kRestRetryHealerManaPct;
    if (lines)
    {
        std::uint64_t const waited = s.waitMs;
        ++s.perStep.total;
        ++s.perStep.restRetry;
        ++s.runCount;
        s.waitMs = 0;
        Decision d;
        d.action = Action::Replan;
        d.counted = true;
        d.why = "rest-retry: the party is at the rest lines (health " + Pct(o.healthMin) + " %, healer mana " +
            Pct(o.healerMana) + " %) after " + std::to_string(waited) + " ms; replanning step " + std::to_string(o.ask.step);
        return d;
    }
    if (s.waitMs == kRestRetryMaxWaitMs)
    {
        s.waitMs = kExpiredMs;
        return Refuse("rest-retry: the party is still short after " + std::to_string(kRestRetryMaxWaitMs / 1000) +
            " s (health " + Pct(o.healthMin) + " %, healer mana " + Pct(o.healerMana) + " %): the pause stands");
    }
    Decision d;
    d.action = Action::Wait;
    d.why = "rest-retry: waiting for the party's lines (health " + Pct(o.healthMin) + " %, healer mana " +
        Pct(o.healerMana) + "%, " + std::to_string(s.waitMs / 1000) + " s of " +
        std::to_string(kRestRetryMaxWaitMs / 1000) + " s)";
    return d;
}

inline Decision FightOver(State& s, Obs const& o, std::uint32_t dt)
{
    if (s.perStep.total >= kMaxRemediesPerStep)
        return BudgetRefusal(s.perStep.total, kMaxRemediesPerStep);
    if (s.perStep.fightOver >= kMaxFightOverPerStep)
        return BudgetRefusal(s.perStep.fightOver, kMaxFightOverPerStep);
    if (s.runCount >= o.caps.maxPerRun)
        return BudgetRefusal(s.runCount, o.caps.maxPerRun);

    if (o.partyDead)
    {
        s.quietMs = 0;
        return Refuse("fight-over: a member is dead: the pause stands");
    }
    if (o.partyInCombat)
    {
        s.quietMs = 0;
        Decision d;
        d.action = Action::Wait;
        d.why = "fight-over: waiting for the party to leave combat";
        return d;
    }
    s.quietMs = AddCapped(s.quietMs, dt, kFightOverQuietMs);
    if (s.quietMs >= kFightOverQuietMs)
    {
        ++s.perStep.total;
        ++s.perStep.fightOver;
        ++s.runCount;
        s.quietMs = 0;
        Decision d;
        d.action = Action::Replan;
        d.counted = true;
        d.why = "fight-over: the party is out of combat with 0 dead after " + std::to_string(kFightOverQuietMs / 1000) +
            " s; replanning step " + std::to_string(o.ask.step);
        return d;
    }
    Decision d;
    d.action = Action::Wait;
    d.why = "fight-over: waiting for " + std::to_string(kFightOverQuietMs / 1000) + " s out of combat with 0 dead (" +
        std::to_string(s.quietMs) + " ms)";
    return d;
}

inline Decision KillHelp(State& s, Obs const& o)
{
    if (s.perStep.total >= kMaxRemediesPerStep)
        return BudgetRefusal(s.perStep.total, kMaxRemediesPerStep);
    if (s.perStep.kills >= kMaxKillsPerStep)
        return BudgetRefusal(s.perStep.kills, kMaxKillsPerStep);
    if (s.runCount >= o.caps.maxPerRun)
        return BudgetRefusal(s.runCount, o.caps.maxPerRun);
    if (s.runKills >= o.caps.maxKills)
        return BudgetRefusal(s.runKills, o.caps.maxKills);

    std::string const unit = std::to_string(o.ask.entry) + " " + std::to_string(o.ask.guid);
    if (o.stepIsBoss)
        return Refuse("kill-help: the paused step is a boss step: the pause stands");
    if (!o.unit.found)
        return Refuse("kill-help: unit " + unit + " was not found: the pause stands");
    if (!o.unit.alive)
        return Refuse("kill-help: unit " + unit + " is dead: the pause stands");
    if (o.unit.boss)
        return Refuse("kill-help: unit " + unit + " is a boss: the pause stands");
    if (o.unit.encounter)
        return Refuse("kill-help: unit " + unit + " is an encounter member: the pause stands");
    if (o.unit.inCombat)
        return Refuse("kill-help: unit " + unit + " is in combat: the pause stands");
    if (!o.unit.sameMap || o.unit.yd > kKillMaxYd)
        return Refuse("kill-help: unit " + unit + (o.unit.sameMap
            ? " is " + Pct(o.unit.yd) + " yd from the lead bot (over " + std::to_string(int(kKillMaxYd)) + " yd)"
            : std::string(" is on another map")) + ": the pause stands");
    if (o.partyDead)
        return Refuse("kill-help: a member is dead: the pause stands");
    if (o.partyInCombat)
        return Refuse("kill-help: the party is in combat: the pause stands");

    ++s.perStep.total;
    ++s.perStep.kills;
    ++s.runCount;
    ++s.runKills;
    Decision d;
    d.action = Action::KillThenReplan;
    d.counted = true;
    d.help = true;
    d.why = "kill-help: killing unit " + unit + " for step " + std::to_string(o.ask.step) + ", then replanning";
    return d;
}

inline Decision Compute(State& s, Obs const& o, std::uint32_t dt)
{
    if (o.ask.kind == AdjustKind::None)
        return Decision{};

    ResetForStep(s, o.ask.step);

    if (o.playerLed)
        return Refuse("a player-led run never self-adjusts: the pause stands");
    if (o.raid)
        return Refuse("a raid run never self-adjusts: the pause stands");

    switch (o.ask.kind)
    {
        case AdjustKind::RestRetry: return RestRetry(s, o, dt);
        case AdjustKind::FightOver: return FightOver(s, o, dt);
        case AdjustKind::KillHelp: return KillHelp(s, o);
        default: return Decision{};
    }
}
} // namespace detail

// Decides one tick of a paused run. `dt` is this tick's milliseconds. Updates `s` only in mode 1 for a decision that
// carries (a granted remedy, or an accumulated rest-retry / fight-over wait); mode 0 and a None ask are silent and
// leave `s` untouched; mode 2 returns Action::None with the proposed decision in `why` and leaves `s` untouched.
inline Decision Decide(State& s, Obs const& o, std::uint32_t dt)
{
    if (o.mode == kModeOff || o.ask.kind == AdjustKind::None)
        return Decision{};
    if (o.mode == kModeDry)
    {
        State shadow = s;
        Decision const proposed = detail::Compute(shadow, o, dt);
        Decision d;
        d.action = Action::None;
        if (proposed.action == Action::None)
            d.why = "dry: " + proposed.why;
        else
        {
            char const* what = proposed.action == Action::Wait ? "wait"
                : proposed.action == Action::Replan ? "replan" : "kill-then-replan";
            d.why = std::string("dry: would ") + what + ": " + proposed.why;
        }
        if (d.why.empty())
            d.why = "dry: no action";
        return d;
    }
    if (o.mode != kModeOn)
        return Decision{};
    return detail::Compute(s, o, dt);
}
} // namespace selfadjust
} // namespace run
} // namespace TortoiseBots
