#pragma once

#include "AreaSpellSafetyPolicy.h"

#include <vector>

namespace ai
{
    constexpr std::size_t kAreaPackMinimum = 3;

    enum class AreaPackRefusal { Legacy, None, Count, Control, Idle, Loose, Mana, Reach };
    // LooseTrash: a loose normal enemy that AiPlayerbot.DungeonRunLooseTrash lets an area spell hit
    // (ThreatIgnoresLooseTrash). It is a target like a held one, but no tank holds it, so its threat reading is not used
    // (AreaPackReadsThreat).
    enum class AreaPackHolder { Loose, Tank, Pet, Player, LooseTrash };

    struct AreaPackPoint { float x = 0, y = 0, z = 0; };

    struct AreaPackCircle
    {
        AreaPackPoint center;
        float radius;
    };

    struct AreaPackUnit
    {
        AreaPackPoint position;
        float reach;
        AreaPackHolder holder;
        bool damageable;

        // Whether the area spell may hit it; a loose one that may not refuses every point that reaches it.
        bool IsHeld() const { return holder != AreaPackHolder::Loose; }
    };

    struct AreaPackPlan
    {
        AreaPackRefusal refusal = AreaPackRefusal::Legacy;
        AreaPackPoint point;
        std::size_t count = 0;
        std::uint8_t threat = 0;
    };

    inline float AreaPackDistance(AreaPackPoint const& a, AreaPackPoint const& b)
    {
        return std::hypot(a.x - b.x, a.y - b.y);
    }

    inline bool UsesTankAreaPack(bool groupedPve, bool boss, bool hasLivingTank, std::size_t enemies)
    {
        return groupedPve && !boss && hasLivingTank && enemies >= kAreaPackMinimum;
    }

    inline bool AreaPackHeld(AreaPackHolder holder, bool botLedRun, std::size_t enemies = 0, float healthPct = 0)
    {
        return holder == AreaPackHolder::Tank || (!botLedRun && (holder == AreaPackHolder::Pet ||
            (holder == AreaPackHolder::Player && enemies >= kAreaPackMinimum && healthPct > 50.0f)));
    }

    inline bool AreaPackUsesHolderThreat(AreaPackHolder holder)
    {
        return holder == AreaPackHolder::Pet || holder == AreaPackHolder::Player;
    }

    // Whether the enemy's threat reading counts toward the plan's threat (the veto of the cast).
    inline bool AreaPackReadsThreat(AreaPackHolder holder)
    {
        return holder != AreaPackHolder::Loose && holder != AreaPackHolder::LooseTrash;
    }

    inline AreaPackRefusal AreaPackPowerRefusal(std::uint32_t mana, std::uint32_t cost)
    {
        return mana >= cost ? AreaPackRefusal::None : AreaPackRefusal::Mana;
    }

    // Intersections include the edges of overlapping hit circles, where a shifted point can keep the most targets.
    template <class Consider>
    void AreaPackIntersections(AreaPackCircle const& a, AreaPackCircle const& b, Consider consider)
    {
        float const dx = b.center.x - a.center.x;
        float const dy = b.center.y - a.center.y;
        float const distance = std::hypot(dx, dy);
        if (distance == 0 || distance > a.radius + b.radius || distance < std::fabs(a.radius - b.radius))
            return;

        float const along = (a.radius * a.radius - b.radius * b.radius + distance * distance) / (2 * distance);
        float const across = std::sqrt(std::max(0.0f, a.radius * a.radius - along * along));
        float const x = a.center.x + dx * along / distance;
        float const y = a.center.y + dy * along / distance;
        float const ox = dy * across / distance;
        float const oy = dx * across / distance;
        consider({x + ox, y - oy, a.center.z});
        consider({x - ox, y + oy, a.center.z});
    }

    template <class Project, class Guard>
    AreaPackPlan FindAreaPack(std::vector<AreaPackUnit> const& enemies, std::vector<AreaPackCircle> const& control,
        float radius, Project project, Guard guard)
    {
        using Refusal = AreaPackRefusal;
        AreaPackPlan best{Refusal::Count, {}, 0};
        if (enemies.size() < kAreaPackMinimum)
            return best;

        // Keep candidate points inside the hit boundary and outside the control boundary after float rounding.
        constexpr float padding = 0.02f;
        std::vector<AreaPackCircle> hits;
        AreaPackPoint center;
        for (AreaPackUnit const& enemy : enemies)
        {
            if (!enemy.damageable || !enemy.IsHeld())
                continue;
            hits.push_back({enemy.position, radius + enemy.reach - padding});
            center.x += enemy.position.x;
            center.y += enemy.position.y;
            center.z += enemy.position.z;
        }
        if (hits.size() < kAreaPackMinimum)
        {
            best.refusal = enemies.size() > hits.size() &&
                std::any_of(enemies.begin(), enemies.end(), [](auto const& e) { return !e.IsHeld(); })
                ? Refusal::Loose : Refusal::Count;
            return best;
        }

        std::size_t refusedCount = 0;
        auto consider = [&](AreaPackPoint point)
        {
            std::size_t possible = 0;
            for (auto const& hit : hits)
                possible += AreaPackDistance(point, hit.center) < hit.radius + padding;
            if (possible < kAreaPackMinimum || possible <= best.count)
                return;

            Refusal refusal = project(point) ? Refusal::None : Refusal::Reach;
            std::size_t count = 0;
            bool loose = false;
            for (auto const& enemy : enemies)
            {
                if (!SpellHitsUnit(AreaPackDistance(point, enemy.position), point.z - enemy.position.z,
                        radius, enemy.reach))
                    continue;
                loose |= !enemy.IsHeld();
                count += enemy.IsHeld() && enemy.damageable;
            }
            if (count < kAreaPackMinimum || count <= best.count)
                return;

            if (refusal == Refusal::None)
                refusal = guard(point);
            if (refusal == Refusal::None && loose)
                refusal = Refusal::Loose;
            if (refusal == Refusal::None)
                best = {refusal, point, count};
            else if (refusedCount < count && best.count == 0)
            {
                refusedCount = count;
                best.refusal = refusal;
            }
        };

        float const n = static_cast<float>(hits.size());
        consider({center.x / n, center.y / n, center.z / n});
        if (best.count == hits.size())
            return best;

        for (std::size_t i = 0; i < hits.size() && best.count < hits.size(); ++i)
        {
            auto const& hit = hits[i];
            consider(hit.center);
            for (std::size_t j = 0; j < i; ++j)
                AreaPackIntersections(hit, hits[j], consider);
            for (auto const& blocked : control)
            {
                AreaPackIntersections(hit, {blocked.center, blocked.radius + padding}, consider);
                float const distance = AreaPackDistance(hit.center, blocked.center);
                float const scale = distance > 0 ? hit.radius / distance : 0;
                consider({hit.center.x + (hit.center.x - blocked.center.x) * scale,
                    hit.center.y + (hit.center.y - blocked.center.y) * scale, hit.center.z});
            }
        }
        // Several protected circles can leave an opening completely inside the hit circles.
        for (std::size_t i = 0; i < control.size() && best.count < hits.size(); ++i)
            for (std::size_t j = 0; j < i; ++j)
                AreaPackIntersections({control[i].center, control[i].radius + padding},
                    {control[j].center, control[j].radius + padding}, consider);
        return best;
    }
}
