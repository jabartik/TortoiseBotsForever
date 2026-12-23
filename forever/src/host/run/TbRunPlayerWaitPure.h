#pragma once

// The chat line of a player-led run that waits on its player (test: forever/tools/test_player_commander.cpp, player_wait_line).
// The wait note says what he can do (stand still, come closer, follow, walk to the next pack); he sees it only when he asks for
// the status, so after kSayAfterMs the run says it once.

#include <cstddef>
#include <cstdint>
#include <string>

namespace TortoiseBots
{
namespace run
{
namespace playerwait
{

constexpr std::uint32_t kSayAfterMs = 20000;

struct Wait
{
    std::string subject;          // the pack or step he was last asked about
    std::uint32_t ms = 0;         // how long it has asked without a break
    bool said = false;            // ... and whether the line went out for it
};

// The pack or step a player-led wait note asks him about (PlayerLed::NotReadyNote and IdleNote), or "" when it asks nothing of him.
inline std::string WaitsForPlayerOn(std::string const& note)
{
    auto const between = [&note](char const* before, char const* after)
    {
        std::string const head = before;
        if (note.compare(0, head.size(), head) != 0)
            return std::string();
        std::size_t const end = note.find(after, head.size());
        return end == std::string::npos ? std::string() : note.substr(head.size(), end - head.size());
    };
    std::string subject = between("pull ready: ", ", stand still to pull");
    if (subject.empty())
        subject = between("pull ready: ", ", the tank does not see it yet");
    if (subject.empty())
        subject = between("holding ", ": your bots stay");
    if (!subject.empty())
        return subject;
    // "next: <step>, <n> yd <way>[, one floor down] (...)": the yards change as he walks, the step is what he is asked about.
    std::string const next = between("next: ", " (the run does it when you stand within ");
    std::size_t const yards = next.rfind(" yd ");
    if (yards == std::string::npos)
        return std::string();
    std::size_t const cut = next.rfind(", ", yards);
    return cut == std::string::npos ? std::string() : next.substr(0, cut);
}

// One tick of a wait: true when the line is to be said now. A break starts the time over; the same subject is said once.
inline bool SayDue(Wait& wait, std::string const& subject, std::uint32_t dtMs)
{
    if (subject.empty())
    {
        wait.ms = 0;
        return false;
    }
    if (subject != wait.subject)
    {
        wait = Wait{ subject, 0, false };
        return false;
    }
    wait.ms += dtMs;
    if (wait.said || wait.ms < kSayAfterMs)
        return false;
    wait.said = true;
    return true;
}
} // namespace playerwait
} // namespace run
} // namespace TortoiseBots
