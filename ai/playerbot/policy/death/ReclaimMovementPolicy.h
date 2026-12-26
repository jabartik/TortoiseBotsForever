#pragma once

#include <cstdint>
#include <optional>

namespace ai
{
    struct ReclaimEscapeWalk
    {
        void Note(std::uint32_t before, std::uint32_t after, bool active)
        {
            if (active && before != after)
                spline = after;
        }

        bool Owns(std::uint32_t current, bool active) const { return active && spline == current; }

    private:
        std::optional<std::uint32_t> spline;
    };

    struct ReclaimBreathWatch
    {
        bool NeedsUpdate(bool submerged) const { return submerged || underwaterSinceMs || surfaceSinceMs || retrySinceMs; }

        // MovePoint only queues a walk: its spline starts at the next movement update, so it has no spline id to note yet.
        // The order keeps where the swim goes; a running walk that ends there, while the surfacing lasts, is the swim.
        void OrderSwim(float x, float y, float z)
        {
            swimOrdered = true;
            swimX = x;
            swimY = y;
            swimZ = z;
        }

        bool OwnsSwim(float endX, float endY, float endZ) const
        {
            float const dx = endX - swimX, dy = endY - swimY, dz = endZ - swimZ;
            return swimOrdered && surfaceSinceMs && dx * dx + dy * dy + dz * dz < 0.01f;
        }

        bool swimOrdered = false;
        float swimX = 0.0f, swimY = 0.0f, swimZ = 0.0f;
        std::uint32_t underwaterSinceMs = 0;
        std::uint32_t surfaceSinceMs = 0;
        std::uint32_t retrySinceMs = 0;
    };
}
