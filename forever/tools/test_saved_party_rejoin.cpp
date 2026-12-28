// Standalone check of host/player/TbSavedPartyPure.h: a bot that is already a member of its player's saved party keeps
// its own place on `.bot add`, and `.bot remove`/`.bot uninvite` reach an offline member of that party.
//   cd <worktree> && g++ -std=c++17 -O1 -Wall -Wextra -I forever/src \
//     forever/tools/test_saved_party_rejoin.cpp -o /tmp/test_saved_party_rejoin && /tmp/test_saved_party_rejoin
#include "host/player/TbSavedPartyPure.h"
#include "host/TbRaidGroupsPure.h"

#include <cstdio>

using TortoiseBots::player::IsOfflinePartyMember;
using TortoiseBots::player::MayManageOfflineMember;
using TortoiseBots::player::MembersCountingOwnPlace;
using TortoiseBots::player::OnWayAddsMember;
using TortoiseBots::player::OfflineMemberFacts;
using TortoiseBots::player::ReclaimsOwnPlace;
using TortoiseBots::player::SavedPlaceFacts;

namespace
{
int failures = 0;
int checks = 0;

void Check(bool ok, char const* what)
{
    ++checks;
    if (!ok)
    {
        ++failures;
        std::printf("FAIL: %s\n", what);
    }
}

void TestFullSavedPartyOfFourOfflineBots()
{
    // The saved party is the player plus four offline bots: five members. The bot being added is one of them, so it
    // needs no free place: the party stays at five and is accepted even with raids off.
    SavedPlaceFacts const saved{ true, false };
    Check(ReclaimsOwnPlace(saved), "a saved member of the player's own party reclaims its place");
    Check(MembersCountingOwnPlace(5, saved) == 4, "its own slot is not counted twice");
    Check(TortoiseBots::raidgroups::PlanJoin(false, false, MembersCountingOwnPlace(5, saved)).code.empty(),
        "a full five-member party accepts its own returning member with raids off");

    // `.bot remove` / `.bot uninvite` see it as an offline member of the party, and its own account may manage it.
    Check(IsOfflinePartyMember({ false, true, false }), "an offline saved member is reachable");
    Check(MayManageOfflineMember(false, true, false), "the owner's own bot may be managed");
    Check(MayManageOfflineMember(true, false, false), "a GameMaster may manage it");
    Check(MayManageOfflineMember(false, false, true), "a guild bot controller may manage it");
    Check(!MayManageOfflineMember(false, false, false), "a stranger never manages it");
}

void TestOnePlaceHeldByAnotherPlayersOfflineCharacter()
{
    // A party of five where one place is held by another player's offline character: a new own bot is not a member, so
    // it adds a sixth member and is still refused as full. That other character is not ours to manage or remove.
    SavedPlaceFacts const notMember{ false, false };
    Check(!ReclaimsOwnPlace(notMember), "a character not in the saved party needs a free place");
    Check(MembersCountingOwnPlace(5, notMember) == 5, "the other player's place still counts");
    Check(TortoiseBots::raidgroups::PlanJoin(false, false, MembersCountingOwnPlace(5, notMember)).code == "party-full",
        "the party is still full");
    Check(!MayManageOfflineMember(false, false, false), "another player's character is never managed");
    Check(!MayManageOfflineMember(false, false, false), "even when it sits in the saved party");

    // A returning own member still reclaims only its own place; an extra own bot is still refused.
    SavedPlaceFacts const member{ true, false };
    Check(MembersCountingOwnPlace(5, member) == 4, "the own returning member reclaims its own place");
    Check(TortoiseBots::raidgroups::PlanJoin(false, false, MembersCountingOwnPlace(5, member)).code.empty(),
        "the owner returns into its own place");
}

void TestBotThatMeanwhileJoinedAnotherParty()
{
    // The old saved slot is not its place any more: it is a member of another party. It adds a member and is refused on a
    // full party, and it is not an offline member of this party to remove or uninvite.
    SavedPlaceFacts const other{ true, true };
    Check(!ReclaimsOwnPlace(other), "a bot that joined another party reclaims no place");
    Check(MembersCountingOwnPlace(5, other) == 5, "its old slot does not free a place");
    Check(TortoiseBots::raidgroups::PlanJoin(false, false, MembersCountingOwnPlace(5, other)).code == "party-full",
        "the party remains full for it");
    Check(!IsOfflinePartyMember({ false, true, true }), "not an offline member of this party any more");

    // Online is not offline either.
    Check(!IsOfflinePartyMember({ true, true, false }), "an online character takes the online path");
    Check(!IsOfflinePartyMember({ false, false, false }), "a non-member is not an offline party member");
}

void TestFourSavedBotsComeBackInOrderAfterAReconnect()
{
    // A reconnect within a second: four `.bot add` in a row, each a saved member on its way back to its own place.
    // The saved group (player plus four offline bots) counts its members once each; a saved bot on its way adds no member.
    uint32 onWaySaved = 0;
    for (int bot = 0; bot < 4; ++bot)
    {
        SavedPlaceFacts const saved{ true, false };
        uint32 members = MembersCountingOwnPlace(5, saved);
        for (uint32 pending = 0; pending < onWaySaved; ++pending)
            if (OnWayAddsMember(true, true, true))
                ++members;
        Check(members == 4, "each saved bot comes back into its own place without counting twice");
        Check(TortoiseBots::raidgroups::PlanJoin(false, false, members).code.empty(),
            "all four saved bots come back after a reconnect");
        ++onWaySaved;
    }
    // A fifth stranger has no place in this group: the saved bots on their way do not free one for it.
    uint32 strangerMembers = MembersCountingOwnPlace(5, { false, false });
    for (uint32 pending = 0; pending < onWaySaved; ++pending)
        if (OnWayAddsMember(true, true, true))
            ++strangerMembers;
    Check(strangerMembers == 5, "the four saved bots count once each for a stranger");
    Check(TortoiseBots::raidgroups::PlanJoin(false, false, strangerMembers).code == "party-full",
        "a fifth stranger is still refused on the full party");
    Check(OnWayAddsMember(true, true, false), "a bot without a place in this group counts on its way in");
    Check(!OnWayAddsMember(true, false, false), "a bot on its way to another master does not count");
    Check(!OnWayAddsMember(false, true, false), "a bot not joining yet does not count");
}

void TestAnEmptySavedPartyHasNoReclaim()
{
    Check(MembersCountingOwnPlace(0, { true, false }) == 0, "an empty count is never underflowed");
    Check(MembersCountingOwnPlace(1, { true, false }) == 0, "the single member reclaims its own place");
}
}

int main()
{
    TestFullSavedPartyOfFourOfflineBots();
    TestOnePlaceHeldByAnotherPlayersOfflineCharacter();
    TestBotThatMeanwhileJoinedAnotherParty();
    TestFourSavedBotsComeBackInOrderAfterAReconnect();
    TestAnEmptySavedPartyHasNoReclaim();
    std::printf("%d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
