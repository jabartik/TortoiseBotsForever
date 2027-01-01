#pragma once
#include "ObjectGuid.h"

namespace TortoiseBots
{
struct BotMgr
{
    static BotMgr& Instance() { static BotMgr mgr; return mgr; }
    bool IsFreeBot(ObjectGuid) const { return free; }
    bool free = true;
};
}
