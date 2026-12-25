#pragma once
#include "Player.h"

namespace ObjectAccessor
{
inline Player* FindPlayer(ObjectGuid guid)
{
    auto const it = fake::players.find(guid.counter);
    return it == fake::players.end() ? nullptr : it->second;
}
}
