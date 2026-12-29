#pragma once

#include "Log.h"

#include <chrono>

namespace TbCharStore
{
class ReadRetry
{
public:
    bool Ready() const { return _ready; }
    bool Waiting() const { return _retryAt != Clock::time_point{}; }
    bool Due() const { return !Waiting() || Clock::now() >= _retryAt; }

    void Defer()
    {
        _ready = false;
        _retryAt = Clock::now();
    }

    bool Finish(bool complete, char const* table, std::chrono::seconds delay = std::chrono::seconds(30))
    {
        if (complete && Waiting())
            TC_LOG_INFO("tortoisebots", "TortoiseBots: `{}` read recovered", table);
        else if (!complete && !Waiting())
            TC_LOG_WARN("tortoisebots", "TortoiseBots: `{}` read is unknown; retrying in {} seconds", table, delay.count());
        _ready = complete;
        _retryAt = complete ? Clock::time_point{} : Clock::now() + delay;
        return complete;
    }

private:
    using Clock = std::chrono::steady_clock;
    bool _ready = false;
    Clock::time_point _retryAt{};
};
}
