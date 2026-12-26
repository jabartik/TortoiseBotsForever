// The two decisions about an own alt that was added and then taken out of the group, without the core: who is remembered
// as its adder after a master binding, and whether it leaves the world when that player does. No core header and no legacy
// type; tested standalone by forever/tools/test_added_alt.cpp. The host half is forever/src/TbBotMgr.cpp
// (`BotMgr::BindMaster`, `BotMgr::OnPlayerLogout`).
#pragma once

#include <cstdint>

namespace TortoiseBots
{
namespace player
{
// What a master binding does to the remembered adder.
enum class AddedBy : std::uint8_t
{
    Keep,        // the memory stays as it is
    NewMaster,   // the new master is remembered
    Nobody,      // the memory is cleared
};

// Only a real player taking over an owned character changes the memory: he is remembered when the character is one of
// his Battle.net account, else nobody is. A bot that leads a run may be the master for a while without changing it.
// Battle.net account 0 is "not known" and matches nobody.
inline AddedBy AddedByAfterBind(bool owned, bool masterEmpty, bool masterIsBot, std::uint32_t playerBnet,
    std::uint32_t characterBnet)
{
    if (!owned || masterEmpty || masterIsBot)
        return AddedBy::Keep;
    return characterBnet && playerBnet == characterBnet ? AddedBy::NewMaster : AddedBy::Nobody;
}

// Whether a bot with no master leaves the world together with the leaving player, who added it. A bot whose master is the
// leaving player is not judged here. An alt that plays on its own stays. `autonomous` is asked last, and only for a bot
// that would leave otherwise: the host's answer takes a lock, and this runs for every bot at every logout.
template <class Autonomous>
inline bool LeavesWithAdder(bool masterEmpty, bool addedByLeaving, std::uint32_t leavingBnet, std::uint32_t characterBnet,
    Autonomous const& autonomous)
{
    return masterEmpty && addedByLeaving && leavingBnet && characterBnet == leavingBnet && !autonomous();
}
}
}
