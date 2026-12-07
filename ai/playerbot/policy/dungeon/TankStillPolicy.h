// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) Karrz (Karrz1). From WoW Forever Bots (Karrz1/TrinityCore, src/modules/PlayerbotV2/Bot/Dungeon/TankStill.h, dd08ccf5d7), GPL-2.0-or-later; used in this AGPL-3.0 module under the "or later" grant.

// When the dungeon run's tank stands in one place out of combat, say why, once every 30 s ([tank_still] in the server log). The run's own
// note names the rule that last held it, and only when that rule is the one holding; a tank can also stand for a rule that never reaches
// the note (a drink, a pull-back wait, a walk that leads nowhere). This watches the tank's position instead and lists everything about the
// group a tank would wait for: its own health and mana, every member that is dead, outside the instance, far, hurt or low on mana. Log only:
// it changes nothing the tank does.
//
// Pure logic on plain values, no core include: forever/tools/test_karrz_stall_guards.cpp runs it standalone. The caller (TbRun.cpp,
// TankStillNote) fills the inputs from the party and writes the line.

#pragma once

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace ai
{
namespace stall
{

constexpr float kTankStillYd = 2.0f;             // less than this from where it stopped is still standing
constexpr std::uint32_t kTankStillNoteMs = 30000u;  // the first line after 30 s standing, then one every 30 s

// The marks a tank waits for, the same as the run's own pull and rest gates.
struct TankStillLimits
{
    int lowHpPct = 70;              // a member under this is waited for to be healed
    float healerFarYd = 40.0f;      // a healer beyond this is too far to heal the pull
    float otherFarYd = 50.0f;       // any other member beyond this has fallen behind
    int healerManaPct = 80;         // the run's rest end for a healer
    int otherManaPct = 60;          // ... and for any other mana user
};

struct TankStillSelf
{
    int hpPct = 100;
    int manaPct = -1;  // -1: no mana (warrior, bear)
};

struct TankStillMember
{
    std::string name;
    bool online = true;
    bool alive = true;
    bool ghost = false;        // released and running back
    bool otherMap = false;     // not inside this instance
    bool healer = false;
    float yd = 0.0f;           // from the tank
    int hpPct = 100;
    int manaPct = -1;          // -1: no mana
};

struct TankStillWatch
{
    std::uint32_t map = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;  // where it stopped
    std::uint32_t sinceMs = 0;           // since when it stands there; 0 = not watching
    std::uint32_t notedMs = 0;           // the last line
};

// Call every tick. `watching` = a living tank in an instance, out of combat, its group's dungeon run on. Returns how long it has
// stood (ms) when a line is due, else 0.
inline std::uint32_t TankStillDue(TankStillWatch& w, bool watching, std::uint32_t map, float x, float y, float z, std::uint32_t nowMs)
{
    if (!watching)
    {
        w.sinceMs = 0;
        return 0;
    }
    float const dx = x - w.x, dy = y - w.y, dz = z - w.z;
    if (w.sinceMs == 0 || map != w.map || dx * dx + dy * dy + dz * dz >= kTankStillYd * kTankStillYd)
    {
        w.map = map;
        w.x = x;
        w.y = y;
        w.z = z;
        w.sinceMs = nowMs ? nowMs : 1u;
        w.notedMs = w.sinceMs;
        return 0;
    }
    if (nowMs - w.notedMs < kTankStillNoteMs)
        return 0;
    w.notedMs = nowMs;
    return nowMs - w.sinceMs;
}

// Everything about the tank and its group that a tank waits for, comma separated; "" when nothing is wrong.
inline std::string TankStillReasons(TankStillSelf const& self, std::vector<TankStillMember> const& members, TankStillLimits const& lim)
{
    std::string out;
    auto add = [&out](std::string const& part)
    {
        if (!out.empty())
            out += ", ";
        out += part;
    };
    char buf[96];
    if (self.hpPct < lim.lowHpPct)
    {
        std::snprintf(buf, sizeof(buf), "own health %d%%", self.hpPct);
        add(buf);
    }
    if (self.manaPct >= 0 && self.manaPct < lim.otherManaPct)
    {
        std::snprintf(buf, sizeof(buf), "own mana %d%%", self.manaPct);
        add(buf);
    }
    for (TankStillMember const& m : members)
    {
        if (!m.online)
            continue;
        if (!m.alive)
        {
            add(m.name + (m.ghost ? " dead (running back)" : " dead"));
            continue;
        }
        if (m.otherMap)
        {
            add(m.name + " outside the instance");
            continue;
        }
        float const farYd = m.healer ? lim.healerFarYd : lim.otherFarYd;
        if (m.yd > farYd)
        {
            std::snprintf(buf, sizeof(buf), "%s far %.0f y", m.healer ? " (healer)" : "", m.yd);
            add(m.name + buf);
        }
        if (m.hpPct < lim.lowHpPct)
        {
            std::snprintf(buf, sizeof(buf), " health %d%%", m.hpPct);
            add(m.name + buf);
        }
        int const mark = m.healer ? lim.healerManaPct : lim.otherManaPct;
        if (m.manaPct >= 0 && m.manaPct < mark)
        {
            std::snprintf(buf, sizeof(buf), " %smana %d%%", m.healer ? "(healer) " : "", m.manaPct);
            add(m.name + buf);
        }
    }
    return out;
}

} // namespace stall
} // namespace ai
