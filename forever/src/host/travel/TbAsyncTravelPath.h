#pragma once

// Long travel routes searched off the world thread (TravelNodeMap::getFullPath, MovementAction::ResolveMovePath).
//
// One route can take a hundred navmesh searches, and on the world thread that held every bot and every player for a
// quarter of a second. Here the bot's turn queues the search and goes on (its current walk keeps running); a pool of
// threads works the queue only inside a slice the bot pass opens before its turns, while the maps are still and the
// world thread waits (runtime/PathJobGate.h says why only then). The finished route is handed back on a later turn of
// the same bot, on the world thread, and goes through the same post-processing as a route built in the turn itself.
//
// The search is the same code with the same inputs as the inline one, so the route is the same; only when it arrives
// changes. A route whose bot logged out, left the map, was teleported or asked for another end is dropped.
//
// Request (the bot's side) is in TbAsyncTravelPathRequest.h, which needs the engine's travel types.
//
// Threading: Request, RunSlice, ForgetBot and Shutdown run on the world thread. StepBegin/StepEnd are the workers'
// checkpoints (WorldPosition::getPathStepFrom); on any other thread they do nothing.

#include <cstdint>
#include <string>

namespace tbhost::travel::asyncpath
{
// Is the worker pool on (AiPlayerbot.TravelPathWorkers resolved to at least one thread)? Off: every route is built
// inline, exactly as before.
bool Enabled();

// The bot pass's slice: drop the searches whose bot is gone or moved on, then let the workers run for at most
// AiPlayerbot.TravelPathSliceUs. Returns the microseconds the world thread spent in it (0 when nothing was queued).
uint64_t RunSlice();

// A bot left the world: its queued search goes, a running one is dropped at its next checkpoint.
void ForgetBot(uint64_t botGuidCounter);

// Server shutdown: no search outlives the bots and the travel data.
void Shutdown();

// The workers' checkpoints around one navmesh search. They may park the thread until the next slice and may end the job
// (an exception the worker catches) when its bot is gone.
bool OnWorkerThread();
void StepBegin();
void StepEnd();
// A checkpoint inside a long stretch between two searches (the travel graph walk): the slice may close here.
void Yield();

struct Stats
{
    uint32_t workers = 0;
    uint64_t queued = 0;        // searches queued
    uint64_t finished = 0;      // searches that ran to the end
    uint64_t delivered = 0;     // routes handed to their bot
    uint64_t queuedRoutes = 0;     // of `queued`: node routes for the travel pick's route check
    uint64_t deliveredRoutes = 0;  // of `delivered`: those node routes
    uint64_t dropped = 0;       // searches or routes thrown away, all reasons
    uint64_t droppedMoved = 0;      // the bot was too far from where it asked
    uint64_t droppedOtherEnd = 0;   // the bot asked for another destination
    uint64_t droppedStale = 0;      // the bot did not come back for it in time
    uint64_t droppedBotChanged = 0; // logged out, other map, teleporting, grouped
    uint64_t slices = 0;
    uint64_t sliceUs = 0;       // world-thread time in slices
    uint64_t maxSliceUs = 0;
    uint64_t maxCloseWaitUs = 0;
    uint64_t maxAnswerMs = 0;   // longest queue-to-route time
    uint64_t searchMsSum = 0;   // queue-to-search-end, summed over the searches that ran out
    uint64_t maxSearchMs = 0;
    uint64_t searchOver5s = 0;  // searches that took longer than 5 s from the ask
    uint64_t maxStepUs = 0;     // longest single navmesh search on a worker
    uint64_t maxLogicUs = 0;    // longest stretch between two checkpoints under the logic token
};
// The counters since the last call (the .tb perf window).
Stats TakeStats();
}
