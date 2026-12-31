#pragma once

#include "Player.h"

namespace tbhost
{
inline bool UseGameObject(Player* bot, GameObject* object)
{
    ++bot->useCalls;
    return bot->GetGameObjectIfCanInteractWith(object->GetGUID()) && !object->GetGOInfo()->GetLockId();
}
}
