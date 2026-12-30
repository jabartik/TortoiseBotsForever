#pragma once

// The safety net for a bot's orders (#1319): a std::exception from reading or carrying out one order ends that order and
// is logged; it does not leave the world update. Pure (no core types), so it is compiled and played alone
// (forever/tools/test_order_guard.py).

#include <cstddef>
#include <cstdint>
#include <exception>
#include <mutex>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace TortoiseBots
{
namespace orderguard
{

inline constexpr std::uint32_t kLogEveryMs = 10000;
inline constexpr std::size_t kWordBytes = 24;

// The first word of an order, for a log line only: cut short, control characters replaced.
inline std::string FirstWord(std::string_view text)
{
    std::string word;
    std::size_t at = text.find_first_not_of(' ');
    for (; at < text.size() && text[at] != ' ' && word.size() < kWordBytes; ++at)
    {
        unsigned char const c = static_cast<unsigned char>(text[at]);
        word += (c < 32 || c == 127) ? '?' : text[at];
    }
    return word;
}

// At most one log line per key (a bot, a sender) in kLogEveryMs.
class LogLimit
{
public:
    bool Due(std::uint64_t key, std::uint32_t nowMs)
    {
        std::lock_guard<std::mutex> const guard(lock_);
        auto const [entry, added] = last_.try_emplace(key, nowMs);
        if (!added && std::uint32_t(nowMs - entry->second) < kLogEveryMs)
            return false;
        entry->second = nowMs;
        return true;
    }

private:
    std::mutex lock_;
    std::unordered_map<std::uint64_t, std::uint32_t> last_;
};

// Runs `step`. A std::exception goes to `dropped` (its what()) and no further; false = that happened.
template <class Step, class Dropped>
bool Run(Step&& step, Dropped&& dropped)
{
    try
    {
        step();
        return true;
    }
    catch (std::exception const& e)
    {
        dropped(e.what());
        return false;
    }
}

// Runs `undo` when the scope ends, also when an exception ends it: for a mark that must not stay set. `undo` must not throw.
template <class Undo>
class AtExit
{
public:
    explicit AtExit(Undo undo) : undo_(std::move(undo)) { }
    ~AtExit() { undo_(); }
    AtExit(AtExit const&) = delete;
    AtExit& operator=(AtExit const&) = delete;

private:
    Undo undo_;
};

} // namespace orderguard
} // namespace TortoiseBots
