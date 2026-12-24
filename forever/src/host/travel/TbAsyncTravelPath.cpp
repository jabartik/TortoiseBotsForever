#include "host/TbCoreGlue.h"
#include "host/travel/TbAsyncTravelPathRequest.h"

#include "runtime/PathJobGate.h"
#include "runtime/PlayerbotAIStorage.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/WorldPosition.h"

#include "Log.h"
#include "MMapManager.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "Timer.h"

#include <algorithm>
#include <chrono>
#include <atomic>
#include <memory>
#include <mutex>
#include <shared_mutex>
#include <thread>
#include <unordered_map>
#include <vector>

namespace tbhost::travel::asyncpath
{
namespace
{
// A route handed back this far from where it was asked for is not this bot's route any more: it is searched again.
constexpr float kStartToleranceYd = 40.0f;
constexpr float kEndToleranceYd = 2.0f;
// A finished route its bot did not come back for within this time is dropped.
constexpr uint32_t kResultTtlMs = 30000;
// Queued and running searches together; a bot that finds the queue full asks again on its next turn.
constexpr std::size_t kMaxActive = 64;

struct Cancelled {};

enum class JobState { Queued, Running, Done, Dropped };

// A bot's search slot: one per kind, so the pick's route check never drops the walk's own route search.
uint64_t SlotOf(uint64_t guid, RouteKind kind)
{
    return (guid << 1) | uint64_t(kind);
}

struct Job
{
    ~Job()
    {
        // A node route nobody took still owns its temporary nodes (a delivered one was moved out).
        answer.route.cleanTempNodes();
    }

    uint64_t id = 0;
    uint64_t guid = 0;
    uint64_t slot = 0;
    RouteKind kind = RouteKind::FullPath;
    float maxLegYd = 0.0f;
    Player* bot = nullptr;
    PlayerbotAI* ai = nullptr;
    uint32_t mapId = 0;
    uint32_t instanceId = 0;
    ai::WorldPosition start;
    ai::WorldPosition end;
    uint32_t askedMs = 0;
    uint32_t doneMs = 0;
    std::atomic<bool> cancel{false};
    JobState state = JobState::Queued;   // under Pool::mutex
    Answer answer;                        // written by the worker before Done, read on the world thread after
};

struct Pool
{
    std::once_flag started;
    unsigned workers = 0;
    std::unique_ptr<TortoiseBots::PathJobGate> gate;
    std::vector<std::thread> threads;
    std::mutex mutex;
    std::unordered_map<uint64_t, std::shared_ptr<Job>> byBot;   // by SlotOf: the bot's one search of a kind
    std::unordered_map<uint64_t, std::shared_ptr<Job>> byId;    // every job a worker may still take or run
    uint64_t nextId = 1;
    bool shutdown = false;
    std::thread::id worldThread;   // the thread that runs the slices
    Stats stats;
};

Pool& ThePool()
{
    static Pool pool;
    return pool;
}

// The worker's own job, for the checkpoints; null on every other thread.
struct WorkerContext
{
    Job* job = nullptr;
    bool running = false;   // holds a gate slot
    bool logic = false;     // holds the logic token
    std::chrono::steady_clock::time_point since;   // start of the current running stretch
};
thread_local WorkerContext t_worker;

// How long the stretch that ends now ran: the longest one is how long a closing slice may wait for this worker.
void NoteStretch(WorkerContext& ctx, bool logic)
{
    uint64_t const us = uint64_t(std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - ctx.since).count());
    Pool& pool = ThePool();
    std::lock_guard<std::mutex> lock(pool.mutex);
    uint64_t& slot = logic ? pool.stats.maxLogicUs : pool.stats.maxStepUs;
    slot = std::max(slot, us);
}

unsigned ResolveWorkers()
{
    int32_t const configured = sPlayerbotAIConfig.travelPathWorkers;
    if (configured >= 0)
        return unsigned(configured);
    // Inside a slice the maps and the world thread wait, so the slice may use every core but one (the network, the
    // database and the OS keep that one). Four searches at once already empty the queue of a 500-bot pool.
    unsigned const cores = std::thread::hardware_concurrency();
    return std::clamp(cores > 1 ? cores - 1 : 1u, 1u, 4u);
}

void RunJob(Pool& pool, std::shared_ptr<Job> const& job)
{
    t_worker = WorkerContext{ job.get(), true, true, std::chrono::steady_clock::now() };
    bool finished = false;
    try
    {
        if (job->cancel.load())
            throw Cancelled{};
        {
            std::lock_guard<std::mutex> lock(pool.mutex);
            job->state = JobState::Running;
        }
        // The search's own Detour query on this thread (the one the core shares per instance is not thread-safe); the
        // read lock is taken per navmesh search, never across a checkpoint (WorldPosition::getPathStepFrom).
        MMAP::ScopedThreadNavMeshQuery threadQuery;
        ai::TravelNodeMap::LastRouteFail().clear();
        ai::WorldPosition::LastPathStepType() = 0;
        if (job->kind == RouteKind::NodeRoute)
        {
            // getFullPath takes the same lock around its own getRoute.
            std::shared_lock<std::shared_timed_mutex> lock(sTravelNodeMap.m_nMapMtx);
            job->answer.route = sTravelNodeMap.getRoute(job->start, job->end, job->answer.beginPath,
                job->answer.endPath, job->bot, job->maxLegYd);
        }
        else
            job->answer.path = ai::TravelNodeMap::getFullPath(job->start, job->end, job->bot, job->maxLegYd);
        job->answer.routeFail = ai::TravelNodeMap::LastRouteFail();
        job->answer.pathStepType = ai::WorldPosition::LastPathStepType();
        finished = true;
    }
    catch (Cancelled const&)
    {
    }
    catch (std::exception const& e)
    {
        TC_LOG_ERROR("tortoisebots", "TortoiseBots: travel path worker: search for bot {} failed: {}", job->guid, e.what());
    }

    {
        std::lock_guard<std::mutex> lock(pool.mutex);
        job->doneMs = getMSTime();
        job->state = finished && !job->cancel.load() ? JobState::Done : JobState::Dropped;
        if (job->state == JobState::Done)
        {
            ++pool.stats.finished;
            uint64_t const ms = getMSTimeDiff(job->askedMs, job->doneMs);
            pool.stats.searchMsSum += ms;
            pool.stats.maxSearchMs = std::max(pool.stats.maxSearchMs, ms);
            pool.stats.searchOver5s += ms > 5000 ? 1 : 0;
        }
        else
            ++pool.stats.dropped;
        pool.byId.erase(job->id);
        auto const it = pool.byBot.find(job->slot);
        if (it != pool.byBot.end() && it->second == job && job->state == JobState::Dropped)
            pool.byBot.erase(it);
    }

    WorkerContext ctx = t_worker;
    t_worker = WorkerContext{};
    if (ctx.running)
        NoteStretch(ctx, ctx.logic);
    if (ctx.running)
    {
        pool.gate->Leave(ctx.logic);
        pool.gate->Abandon();
    }
    else
        pool.gate->Abandon();
}

void WorkerLoop(Pool& pool)
{
    uint64_t id = 0;
    while (pool.gate->TakeJob(id))
    {
        std::shared_ptr<Job> job;
        {
            std::lock_guard<std::mutex> lock(pool.mutex);
            auto const it = pool.byId.find(id);
            if (it != pool.byId.end())
                job = it->second;
        }
        if (!job)
        {
            pool.gate->Finish();
            continue;
        }
        RunJob(pool, job);
    }
}

void StartPool(Pool& pool)
{
    pool.workers = ResolveWorkers();
    if (!pool.workers)
        return;
    pool.gate = std::make_unique<TortoiseBots::PathJobGate>(pool.workers, kMaxActive);
    // Twice as many threads as may run at once: a long search parked between two slices keeps its thread, and the
    // short ones queued behind it still find one.
    unsigned const threads = pool.workers * 2;
    for (unsigned i = 0; i < threads; ++i)
        pool.threads.emplace_back([&pool] { WorkerLoop(pool); });
    TC_LOG_INFO("tortoisebots", "TortoiseBots: travel path workers: {} at once ({} threads), slice up to {} us.",
        pool.workers, threads, sPlayerbotAIConfig.travelPathSliceUs);
}

Pool* LivePool()
{
    Pool& pool = ThePool();
    std::call_once(pool.started, [&pool] { StartPool(pool); });
    return pool.gate && !pool.shutdown ? &pool : nullptr;
}

// Does the job still belong to a bot that may be read in the next slice? World thread, workers parked.
bool StillValid(Job const& job)
{
    Player* const now = ObjectAccessor::FindPlayer(ObjectGuid::Create<HighGuid::Player>(job.guid));
    if (now != job.bot || !now->IsInWorld() || now->IsBeingTeleported())
        return false;
    if (now->GetMapId() != job.mapId || now->GetInstanceId() != job.instanceId)
        return false;
    if (PlayerbotAIStorage::Instance().GetAI(now) != job.ai)
        return false;
    return now->GetGroup() == nullptr;
}

void Drop(Pool& pool, std::shared_ptr<Job> const& job)
{
    // Under pool.mutex.
    job->cancel = true;
    if (job->state == JobState::Queued && pool.gate->Unqueue(job->id))
    {
        job->state = JobState::Dropped;
        pool.byId.erase(job->id);
        ++pool.stats.dropped;
    }
}
}

bool Enabled()
{
    return LivePool() != nullptr;
}

Ask Request(Player* bot, ai::WorldPosition const& start, ai::WorldPosition const& end, Answer& out, RouteKind kind,
    float maxLegYd)
{
    Pool* const pool = bot ? LivePool() : nullptr;
    if (!pool || bot->GetGroup() || bot->GetTransport())
        return Ask::Inline;

    uint64_t const guid = bot->GetGUID().GetCounter();
    uint64_t const slot = SlotOf(guid, kind);
    uint32_t const nowMs = getMSTime();
    std::lock_guard<std::mutex> lock(pool->mutex);

    auto it = pool->byBot.find(slot);
    if (it != pool->byBot.end())
    {
        std::shared_ptr<Job> const job = it->second;
        // The same destination by the rule the route reuse itself applies (MovementAction::ResolveMovePath): an end within
        // a tenth of the trip, so a destination point that shifts a little between turns keeps its search.
        // The pick asks about one exact candidate point, and its neighbours are other candidates.
        float const endTolerance = kind == RouteKind::NodeRoute ? kEndToleranceYd
            : std::max(kEndToleranceYd, job->start.distance(job->end) * 0.1f);
        bool const sameAsk = job->bot == bot && job->mapId == bot->GetMapId() && job->instanceId == bot->GetInstanceId() &&
            job->end.GetMapId() == end.GetMapId() && job->end.distance(end) <= endTolerance &&
            job->maxLegYd == maxLegYd;
        if (job->state == JobState::Done)
        {
            pool->byBot.erase(it);
            bool const fresh = getMSTimeDiff(job->doneMs, nowMs) <= kResultTtlMs;
            if (sameAsk && fresh && job->start.GetMapId() == start.GetMapId() && job->start.distance(start) <= kStartToleranceYd)
            {
                out = std::move(job->answer);
                job->answer.route = ai::TravelNodeRoute();
                ++pool->stats.delivered;
                pool->stats.deliveredRoutes += kind == RouteKind::NodeRoute ? 1 : 0;
                pool->stats.maxAnswerMs = std::max<uint64_t>(pool->stats.maxAnswerMs, getMSTimeDiff(job->askedMs, nowMs));
                return Ask::Ready;
            }
            ++pool->stats.dropped;
            if (!fresh)
                ++pool->stats.droppedStale;
            else if (!sameAsk)
                ++pool->stats.droppedOtherEnd;
            else
                ++pool->stats.droppedMoved;
        }
        else
        {
            // Still queued or running. Another end: this one goes, and the new search waits until it is gone, so a bot
            // never has two at once.
            if (!sameAsk)
            {
                ++pool->stats.droppedOtherEnd;
                Drop(*pool, job);
            }
            if (job->state == JobState::Dropped)
                pool->byBot.erase(it);
            return Ask::Pending;
        }
    }

    auto job = std::make_shared<Job>();
    job->id = pool->nextId++;
    job->guid = guid;
    job->slot = slot;
    job->kind = kind;
    job->maxLegYd = maxLegYd;
    job->bot = bot;
    job->ai = PlayerbotAIStorage::Instance().GetAI(bot);
    job->mapId = bot->GetMapId();
    job->instanceId = bot->GetInstanceId();
    job->start = start;
    job->end = end;
    job->askedMs = nowMs;
    if (!pool->gate->Submit(job->id))
        return Ask::Pending;
    pool->byBot[slot] = job;
    pool->byId[job->id] = job;
    ++pool->stats.queued;
    pool->stats.queuedRoutes += kind == RouteKind::NodeRoute ? 1 : 0;
    return Ask::Pending;
}

uint64_t RunSlice()
{
    Pool& pool = ThePool();
    if (!pool.gate || pool.shutdown)
        return 0;
    pool.worldThread = std::this_thread::get_id();
    uint32_t const nowMs = getMSTime();
    {
        // Every worker is parked here: the bots can be checked without a race, and a job whose bot is gone is told to end
        // at its next checkpoint before it reads that bot again.
        std::lock_guard<std::mutex> lock(pool.mutex);
        for (auto it = pool.byBot.begin(); it != pool.byBot.end();)
        {
            std::shared_ptr<Job> const& job = it->second;
            if (job->state == JobState::Done)
            {
                if (getMSTimeDiff(job->doneMs, nowMs) > kResultTtlMs)
                {
                    ++pool.stats.dropped;
                    it = pool.byBot.erase(it);
                }
                else
                    ++it;
                continue;
            }
            if (!job->cancel.load() && !StillValid(*job))
            {
                ++pool.stats.droppedBotChanged;
                Drop(pool, job);
            }
            if (job->state == JobState::Dropped)
                it = pool.byBot.erase(it);
            else
                ++it;
        }
    }
    TortoiseBots::PathJobGate::SliceStats const slice = pool.gate->RunSlice(std::chrono::microseconds(sPlayerbotAIConfig.travelPathSliceUs));
    if (!slice.opened)
        return 0;
    std::lock_guard<std::mutex> lock(pool.mutex);
    ++pool.stats.slices;
    pool.stats.sliceUs += slice.waitedUs;
    pool.stats.maxSliceUs = std::max(pool.stats.maxSliceUs, slice.waitedUs);
    pool.stats.maxCloseWaitUs = std::max(pool.stats.maxCloseWaitUs, slice.closeWaitUs);
    return slice.waitedUs;
}

namespace
{
void ForgetSlot(Pool& pool, uint64_t botGuidCounter, RouteKind kind)
{
    std::shared_ptr<Job> job;
    {
        std::lock_guard<std::mutex> lock(pool.mutex);
        auto const it = pool.byBot.find(SlotOf(botGuidCounter, kind));
        if (it == pool.byBot.end())
            return;
        job = it->second;
        Drop(pool, job);
        pool.byBot.erase(it);
        if (job->state != JobState::Running)
            return;
    }
    // A started search still holds the bot on its stack (the path generator keeps the unit). It must unwind before the
    // Player is deleted: short slices let it reach its next checkpoint, where the cancel ends it. Only from the world
    // thread between map updates (the logout paths), where a slice is as safe as the pass's own.
    if (std::this_thread::get_id() != pool.worldThread)
        return;
    for (int i = 0; i < 50; ++i)
    {
        {
            std::lock_guard<std::mutex> lock(pool.mutex);
            if (job->state != JobState::Running)
                return;
        }
        pool.gate->RunSlice(std::chrono::microseconds(2000));
    }
    TC_LOG_ERROR("tortoisebots", "TortoiseBots: travel path worker: the search of bot {} did not end at logout", botGuidCounter);
}
}

void ForgetBot(uint64_t botGuidCounter)
{
    Pool& pool = ThePool();
    if (!pool.gate)
        return;
    ForgetSlot(pool, botGuidCounter, RouteKind::FullPath);
    ForgetSlot(pool, botGuidCounter, RouteKind::NodeRoute);
}

void Shutdown()
{
    Pool& pool = ThePool();
    if (!pool.gate)
        return;
    {
        std::lock_guard<std::mutex> lock(pool.mutex);
        pool.shutdown = true;
        for (auto& [id, job] : pool.byId)
            job->cancel = true;
    }
    // Parked searches wake to Stop and end without reading their bot again (Enter answers false, the checkpoint throws).
    pool.gate->Stop();
    for (std::thread& t : pool.threads)
        t.join();
    pool.threads.clear();
    std::lock_guard<std::mutex> lock(pool.mutex);
    pool.byBot.clear();
    pool.byId.clear();
}

bool OnWorkerThread()
{
    return t_worker.job != nullptr;
}

void StepBegin()
{
    WorkerContext& ctx = t_worker;
    if (!ctx.job)
        return;
    Pool& pool = ThePool();
    NoteStretch(ctx, true);
    pool.gate->Leave(true);
    ctx.running = ctx.logic = false;
    if (!pool.gate->Enter(false))
        throw Cancelled{};
    ctx.running = true;
    ctx.since = std::chrono::steady_clock::now();
    if (ctx.job->cancel.load())
        throw Cancelled{};
}

void StepEnd()
{
    WorkerContext& ctx = t_worker;
    if (!ctx.job)
        return;
    Pool& pool = ThePool();
    NoteStretch(ctx, false);
    pool.gate->Leave(false);
    ctx.running = false;
    if (!pool.gate->Enter(true))
        throw Cancelled{};
    ctx.running = ctx.logic = true;
    ctx.since = std::chrono::steady_clock::now();
    if (ctx.job->cancel.load())
        throw Cancelled{};
}

void Yield()
{
    WorkerContext& ctx = t_worker;
    if (!ctx.job)
        return;
    Pool& pool = ThePool();
    NoteStretch(ctx, true);
    pool.gate->Leave(true);
    ctx.running = ctx.logic = false;
    if (!pool.gate->Enter(true))
        throw Cancelled{};
    ctx.running = ctx.logic = true;
    ctx.since = std::chrono::steady_clock::now();
    if (ctx.job->cancel.load())
        throw Cancelled{};
}

Stats TakeStats()
{
    Pool& pool = ThePool();
    std::lock_guard<std::mutex> lock(pool.mutex);
    Stats stats = pool.stats;
    stats.workers = pool.workers;
    pool.stats = Stats();
    return stats;
}
}
