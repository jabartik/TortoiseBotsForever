#pragma once

#include <cstdint>
#include <functional>

#include "MoveSpline.h"
#include "Player.h"

class Player;

enum PathType : uint8_t
{
    PATHFIND_NORMAL = 0,
    PATHFIND_NOPATH = 1,
    PATHFIND_INCOMPLETE = 2,
};

namespace bgtest
{
inline bool pathOk = true;
inline Movement::PointsArray path;

struct PathQuery
{
    float sx = 0.0f;
    float sy = 0.0f;
    float sz = 0.0f;
    float dx = 0.0f;
    float dy = 0.0f;
    float dz = 0.0f;
    bool hasSource = false;
};

inline int pathCalls = 0;
inline PathQuery lastQuery;
using PathScript = std::function<bool(PathQuery const&, PathType&, Movement::PointsArray&)>;
inline PathScript script;
}

class PathGenerator
{
public:
    explicit PathGenerator(Player const* player) : player_(player) {}

    bool CalculatePath(float dx, float dy, float dz, bool force = false)
    {
        if (!player_)
            return false;
        return CalculatePath(player_->x, player_->y, player_->z, dx, dy, dz, force);
    }

    bool CalculatePath(float sx, float sy, float sz, float dx, float dy, float dz, bool = false)
    {
        bgtest::lastQuery = { sx, sy, sz, dx, dy, dz, true };
        ++bgtest::pathCalls;
        PathType type = bgtest::pathOk ? PATHFIND_NORMAL : PATHFIND_NOPATH;
        Movement::PointsArray points;
        bool ok = bgtest::pathOk;
        if (bgtest::script)
            ok = bgtest::script(bgtest::lastQuery, type, points);
        else if (ok)
            points = bgtest::path;
        type_ = type;
        path_ = std::move(points);
        return ok;
    }

    PathType GetPathType() const { return type_; }
    Movement::PointsArray const& GetPath() const { return path_; }
    G3D::Vector3 GetActualEndPosition() const { return path_.empty() ? G3D::Vector3() : path_.back(); }

private:
    Player const* player_;
    PathType type_ = PATHFIND_NORMAL;
    Movement::PointsArray path_;
};
