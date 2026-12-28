// A character that is a member slot of the player's saved party is already in the party: `.bot add` brings it back into
// its own place and adds no member, so it needs no free place. A character that meanwhile joined another party is not in
// its old place, and another player's character in the party still counts. `.bot remove` and `.bot uninvite` reach an
// offline member of the player's own saved party, by the usual owner/hirer/guild-controller/GM rights.
// Pure: no core types, tested by forever/tools/test_saved_party_rejoin.cpp.
#pragma once

#include <cstdint>

namespace TortoiseBots
{
namespace player
{
struct SavedPlaceFacts
{
    bool inCallersGroup = false;   // the saved party holds a member slot for this character
    bool inAnotherGroup = false;   // the character meanwhile is a member of another party
};

inline bool ReclaimsOwnPlace(SavedPlaceFacts const& f)
{
    return f.inCallersGroup && !f.inAnotherGroup;
}

// The member count a join plan sees: a character reclaiming its own saved slot adds no member.
inline std::uint32_t MembersCountingOwnPlace(std::uint32_t groupMembers, SavedPlaceFacts const& f)
{
    return ReclaimsOwnPlace(f) && groupMembers > 0 ? groupMembers - 1 : groupMembers;
}

// A bot on its way into a group (its login has not joined yet) adds a member only when this group holds no place for
// it; a saved member on the way is already counted in the group's members once.
inline bool OnWayAddsMember(bool wantParty, bool sameMaster, bool groupHoldsPlace)
{
    return wantParty && sameMaster && !groupHoldsPlace;
}

struct OfflineMemberFacts
{
    bool online = false;
    bool inCallersGroup = false;
    bool inAnotherGroup = false;
};

inline bool IsOfflinePartyMember(OfflineMemberFacts const& f)
{
    return !f.online && f.inCallersGroup && !f.inAnotherGroup;
}

// Who may act on an offline member: GM, the character's Battle.net owner (his own bot), or a guild bot controller
// (one he may command). Never somebody else's character.
inline bool MayManageOfflineMember(bool callerGm, bool ownsCharacter, bool guildControl)
{
    return callerGm || ownsCharacter || guildControl;
}
}
}
