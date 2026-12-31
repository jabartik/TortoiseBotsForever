#pragma once
class Creature;
namespace tbhost::loot {
void QueueHireLootTurn(Creature const* corpse);
void ReleaseHireLootTurns();
}
