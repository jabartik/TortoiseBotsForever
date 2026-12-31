#include "Player.h"
#include "MoveSplineInit.h"

#include "host/bg/TbBgMapData.h"

namespace Movement
{
int32_t MoveSplineInit::Launch()
{
    if (!_unit)
        return 0;
    ++_unit->movespline->id;
    _unit->movespline->finalized = false;
    _unit->movespline->started = true;
    _unit->lastLaunchedPath = _path;
    return 1;
}
}

namespace TortoiseBots
{
namespace bg
{
BgMapInfo const* BgMapByMapId(std::uint32_t)
{
    static BgMapInfo const info{BgMapKind::Ab, kAbMapId, kAbListId, "Arathi Basin", true, {}};
    return &info;
}
}
}
