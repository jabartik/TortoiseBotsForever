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

// #1265: what a player hears about his run without asking: the lead bot died, the party wiped, the run paused or ended by
// itself, a pull waits for a player healer's mana. One line per kind in kTellAgainMs (the mana line, which a healer low
// at every pull would repeat: kManaTellAgainMs); the wipe line stands for the death line that follows it.
enum class Told : std::uint8_t { Death, Wipe, Pause, End, Raise, Back, Mana };
constexpr std::uint32_t kTellAgainMs = 30000;
constexpr std::uint32_t kManaTellAgainMs = 300000;
constexpr std::uint32_t kWipeCoversDeathMs = 60000; // the death line is due 30 s into a death (kLeadDeadNoteMs)

struct Tell
{
    std::uint32_t atMs[7] = {};
    bool said[7] = {};
};

inline bool TellDue(Tell& t, Told kind, std::uint32_t nowMs)
{
    std::size_t const i = static_cast<std::size_t>(kind);
    std::size_t const wipe = static_cast<std::size_t>(Told::Wipe);
    if (kind == Told::Death && t.said[wipe] && nowMs - t.atMs[wipe] < kWipeCoversDeathMs)
        return false;
    if (t.said[i] && nowMs - t.atMs[i] < (kind == Told::Mana ? kManaTellAgainMs : kTellAgainMs))
        return false;
    t.said[i] = true;
    t.atMs[i] = nowMs;
    return true;
}

// The player told: a player-led run's commander, else the binding's player while he is in the party; 0 (a bot party): nobody.
inline std::uint64_t TellTarget(bool playerLed, std::uint64_t commander, bool bindingPlayerInParty, std::uint64_t bindingPlayer)
{
    return playerLed ? commander : bindingPlayerInParty ? bindingPlayer : 0;
}

// His own `.bot run pause` needs no line.
inline bool PauseIsHisOwn(std::string const& code) { return code == "command"; }

inline std::string DeathLine(std::string const& lead)
{
    return "TortoiseBots: " + lead + ", your lead bot, is dead. The run waits. End the fight or get away from it; your bots "
        "then come back by themselves.";
}

inline std::string WipeLine()
{
    return "TortoiseBots: your bots are dead. The run waits. End the fight or get away from it; your bots then come back "
        "at the entrance.";
}

// `selfEnds`: a pause that ends by itself (the lead back on the map, a joining player gone) asks for nothing.
inline std::string PauseLine(std::string note, bool selfEnds = false)
{
    for (std::size_t at; (at = note.find(".tb run")) != std::string::npos;)
        note.replace(at, 3, ".bot"); // a player has no `.tb`
    std::string const line = "TortoiseBots: the run is paused: " + note;
    return selfEnds || note.find(".bot run resume") != std::string::npos ? line : line + ". Type .bot run resume to go on.";
}

inline std::string DeadLeadPausedLine(std::string const& lead, std::uint32_t minutes)
{
    return "TortoiseBots: the run is paused: " + lead + " has been dead for " + std::to_string(minutes) +
        " minutes. Get out of the fight, type .bot revive all, then .bot run resume.";
}

// A pause that waited for him ended because he is back.
inline std::string BackLine()
{
    return "TortoiseBots: you are back with your bots: the run is going on.";
}

// `plan`: named in the line when given. A map with several plans refuses a start that names none.
inline std::string EndLine(std::string const& reason, std::string const& plan = std::string())
{
    return "TortoiseBots: the run has ended: " + reason + ". Start again with .bot run start" +
        (plan.empty() ? plan : " " + plan) + ".";
}
} // namespace playerwait
} // namespace run
} // namespace TortoiseBots
