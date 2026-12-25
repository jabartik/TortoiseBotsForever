#pragma once

#include <cstdint>
#include <mutex>

namespace ai
{
    // The limits of the automatic jump search (JumpAction: `follow jump`, `chase jump`, the battleground position jump).
    // One failed try made 700-800 navmesh path searches in one server turn and froze the world for seconds when the
    // player stood where the navmesh does not link. Pure rules, no core includes.
    //
    // Dungeon runs' own hops (exact hops, ledge steps, plan rows) do not use this search and are not limited by it.
    inline constexpr std::uint32_t kJumpSearchBudgetMs = 50;   // of all bots together, per server turn
    inline constexpr int kJumpOwnSpotSearches = 6;             // of one try, from where the bot stands
    inline constexpr int kJumpDirections = 8;                  // 45 degrees apart
    inline constexpr std::uint32_t kJumpRetryPauseMs = 10000;  // a bot's own wait after a try that failed
    inline constexpr float kJumpRetryMovedYd = 10.0f;          // the target this far from where the try failed ends it
    inline constexpr float kJumpWalkSlackYd = 5.0f;            // the navmesh snaps both ends of a walk
    inline constexpr std::uint32_t kJumpOrderKeepMs = 2000;    // a player's order that got no time is tried again this long

    // The one pot of search time of a server turn. `turn` is any value that stays the same during a turn and differs in
    // the next. One lock: several map threads share the pot, and it is taken once per path search (milliseconds each).
    // Each thread may finish the search it already started, so a turn costs at most the budget plus one search a thread.
    // Players' orders go first: after a turn in which an order came short, the next one serves no bot's own search.
    class JumpSearchBudget
    {
    public:
        bool Left(std::uint64_t turn, bool order = false)
        {
            std::lock_guard<std::mutex> guard(lock_);
            Roll(turn);
            return spentMs_ < kJumpSearchBudgetMs && (order || !ordersFirst_);
        }

        void OrderShort(std::uint64_t turn)
        {
            std::lock_guard<std::mutex> guard(lock_);
            Roll(turn);
            orderShort_ = true;
        }

        void Charge(std::uint64_t turn, std::uint32_t ms)
        {
            std::lock_guard<std::mutex> guard(lock_);
            Roll(turn);
            spentMs_ += ms;
        }

    private:
        void Roll(std::uint64_t turn)
        {
            if (turn != turn_)
            {
                turn_ = turn;
                spentMs_ = 0;
                ordersFirst_ = orderShort_;
                orderShort_ = false;
            }
        }

        std::mutex lock_;
        std::uint64_t turn_ = 0;
        std::uint64_t spentMs_ = 0;
        bool orderShort_ = false;
        bool ordersFirst_ = false;
    };

    // One try of one bot. MaySearch is asked before each path search: it charges the time since the last question (the
    // search and the collision probes) and says whether the turn has time left. A refused try keeps nothing to go on
    // from: it gives up, and a later one starts anew.
    class JumpSearchMeter
    {
    public:
        using Clock = std::uint32_t (*)(); // wall clock in ms, may wrap

        JumpSearchMeter(JumpSearchBudget& budget, std::uint64_t turn, Clock clock, bool order = false)
            : budget_(budget), turn_(turn), clock_(clock), lastMs_(clock()), order_(order) {}
        ~JumpSearchMeter() { Lap(); }
        JumpSearchMeter(JumpSearchMeter const&) = delete;
        JumpSearchMeter& operator=(JumpSearchMeter const&) = delete;

        // Asked before anything is probed and on every turn of a probing loop: it charges the time and looks at the pot,
        // without counting a search. A loop whose points need no search ends here too.
        bool TimeLeft()
        {
            Lap();
            if (!cut_ && !budget_.Left(turn_, order_))
            {
                cut_ = true;
                if (Short())
                    budget_.OrderShort(turn_);
            }
            started_ = started_ || !cut_;
            return !cut_;
        }

        bool MaySearch()
        {
            if (!TimeLeft())
                return false;
            searched_ = true;
            return true;
        }

        // A search from where the bot stands: only a few a try, so the other take-offs get their share of the time.
        // Refusing one for that reason does not cut the try.
        bool MaySearchOwnSpot()
        {
            if (ownSpot_ >= kJumpOwnSpotSearches)
            {
                ownRefused_ = true;
                return false;
            }
            if (!MaySearch())
                return false;
            ++ownSpot_;
            return true;
        }

        bool Cut() const { return cut_; }           // the budget refused a search
        bool Stopped() const { return cut_ || ownRefused_; } // the try ran into one of its limits
        // An order cut before it had a whole turn's time to itself.
        bool Short() const { return order_ && cut_ && ownMs_ < kJumpSearchBudgetMs; }
        bool Searched() const { return searched_; } // at least one search was let through
        // Whether this was a try: it searched, or it had time and used the pot up with probes alone. One that found the
        // turn's time already gone is none.
        bool Tried() const { return searched_ || (started_ && cut_); }

    private:
        void Lap()
        {
            std::uint32_t const now = clock_();
            budget_.Charge(turn_, now - lastMs_);
            ownMs_ += now - lastMs_;
            lastMs_ = now;
        }

        JumpSearchBudget& budget_;
        std::uint64_t const turn_;
        Clock const clock_;
        std::uint32_t lastMs_;
        bool const order_;
        std::uint32_t ownMs_ = 0;
        bool ownRefused_ = false;
        bool cut_ = false;
        bool searched_ = false;
        bool started_ = false;
        int ownSpot_ = 0;
    };

    // The pot of this world (one world per process), for players' orders and the bots' own searches alike.
    inline JumpSearchBudget& WorldJumpSearchBudget()
    {
        static JumpSearchBudget world;
        return world;
    }

    // A player's order kept for the next turns (PlayerbotAI::UpdateAI tries it again).
    struct JumpOrderKept
    {
        bool armed = false;
        std::uint32_t sinceMs = 0;
        bool fighting = false; // the bot was in combat when the order was kept

        // After an order's search. `noTime`: it found nothing and came short (JumpSearchMeter::Short); else it is done.
        // `retry`: the kept order's own next try, which keeps the first time.
        void After(bool noTime, bool retry, std::uint32_t nowMs, bool inCombat)
        {
            if (noTime && (!armed || !retry))
            {
                sinceMs = nowMs;
                fighting = inCombat;
            }
            armed = noTime;
        }

        // An order given to the bot: a player's new order, jump or other, drops the kept one; its own retry and the bot's own jumps do not.
        void Heard(bool order, bool retry)
        {
            if (order && !retry)
                armed = false;
        }

        // A fight begun since the order drops it.
        bool Due(std::uint32_t nowMs, bool inCombat)
        {
            armed = armed && nowMs - sinceMs < kJumpOrderKeepMs && (fighting || !inCombat);
            return armed;
        }
    };

    // Which way the i-th direction of a search points, in steps of 45 degrees off the line to the target: that line
    // first, then the ones nearest to it on both sides.
    inline int JumpDirectionTurn(int i)
    {
        return (i % 2) ? (i + 1) / 2 : -(i / 2);
    }

    // A bot's wait after a try that failed. A try that works clears it.
    struct JumpRetryPause
    {
        bool armed = false;
        std::uint32_t failedMs = 0;
        float x = 0.0f, y = 0.0f, z = 0.0f; // where the target stood then

        bool Waits(std::uint32_t nowMs, float toX, float toY, float toZ) const
        {
            float const dx = toX - x, dy = toY - y, dz = toZ - z;
            return armed && nowMs - failedMs < kJumpRetryPauseMs &&
                dx * dx + dy * dy + dz * dz <= kJumpRetryMovedYd * kJumpRetryMovedYd;
        }

        void Failed(std::uint32_t nowMs, float toX, float toY, float toZ)
        {
            armed = true;
            failedMs = nowMs;
            x = toX;
            y = toY;
            z = toZ;
        }

        void Clear() { armed = false; }
    };

    inline constexpr float kJumpResumeMovedYd = 3.0f; // bot or target this far from where a try stopped: the directions start anew

    // One bot's place among the directions from its own spot, after the straight one: a try that ran into a limit leaves it
    // where it stopped, so the next one reaches the directions this one did not.
    struct JumpSearchResume
    {
        bool stopped = false;
        int at = 0; // direction times two, plus the speed
        float x = 0.0f, y = 0.0f, z = 0.0f, toX = 0.0f, toY = 0.0f, toZ = 0.0f;

        void Start(float botX, float botY, float botZ, float targetX, float targetY, float targetZ)
        {
            auto const apart = [](float dx, float dy, float dz) { return dx * dx + dy * dy + dz * dz > kJumpResumeMovedYd * kJumpResumeMovedYd; };
            if (stopped && (apart(botX - x, botY - y, botZ - z) || apart(targetX - toX, targetY - toY, targetZ - toZ)))
                Done();
            x = botX;
            y = botY;
            z = botZ;
            toX = targetX;
            toY = targetY;
            toZ = targetZ;
        }

        void StoppedAt(int slot)
        {
            at = slot;
            stopped = true;
        }

        void Done()
        {
            at = 0;
            stopped = false;
        }
    };

    // `tryOne(direction, speed)` over `directions` directions and two speeds, from where `resume` stopped, round.
    template <class Try>
    bool JumpDirectionsFrom(JumpSearchMeter const& meter, JumpSearchResume& resume, int directions, Try tryOne)
    {
        int const slots = directions * 2;
        for (int k = 0; k < slots; ++k)
        {
            int const slot = (resume.at + k) % slots;
            if (tryOne(slot / 2, slot % 2))
            {
                resume.Done();
                return true;
            }
            if (meter.Stopped())
            {
                resume.StoppedAt(slot);
                return false;
            }
        }
        resume.Done();
        return false;
    }

    // The highest a jump goes above its take-off: the same number JumpAction::CanJumpTo refuses by.
    inline float JumpMaxRise(float vSpeed)
    {
        constexpr float kGravity = 19.2911f;
        return vSpeed * vSpeed / (2.0f * kGravity);
    }

    // A spot further under the target than a jump rises can never be its take-off: no search for it.
    inline bool JumpCanRiseTo(float fromZ, float toZ, float maxRise)
    {
        return fromZ + maxRise >= toZ;
    }

    // A landing this far from the target in a straight line cannot have a walk to it of at most maxWalkYd.
    inline bool JumpLandingCanWalk(float straightYd, float maxWalkYd)
    {
        return straightYd <= maxWalkYd + kJumpWalkSlackYd;
    }
}
