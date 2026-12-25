#pragma once
#include "host/TbEngineBrain.h"
#include "ObjectGuid.h"

#include <map>
#include <string>

namespace fake
{
inline std::map<std::uint64_t, ObjectGuid> masters;
}

namespace TortoiseBots
{
class BotMgr
{
public:
    static BotMgr& Instance()
    {
        static BotMgr mgr;
        return mgr;
    }

    ObjectGuid MasterOf(ObjectGuid botGuid) const
    {
        auto const it = fake::masters.find(botGuid.counter);
        return it == fake::masters.end() ? ObjectGuid() : it->second;
    }

    MovementOrder MovementOrderOf(ObjectGuid) const { return MovementOrder{}; }
    void NoteMovementOrder(Player*, std::string const&) {}
};
}
