// Standalone test of the added-alt rules (forever/src/host/player/TbAddedAltPure.h), played as sequences:
//   g++ -std=c++17 -O1 -Wall -Wextra -I forever/src forever/tools/test_added_alt.cpp -o /tmp/test_added_alt
#include "host/player/TbAddedAltPure.h"

#include <cstdint>
#include <cstdio>

namespace p = TortoiseBots::player;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; \
    std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

namespace
{
// Who can be a master. id 0 is nobody.
struct Who
{
    int id = 0;
    std::uint32_t bnet = 0;
    bool bot = false;
};

Who const Nobody{};
Who const Owner{1, 7, false};
Who const OwnersOtherCharacter{2, 7, false};
Who const Second{3, 8, false};
Who const RunLead{4, 0, true};

// What BotMgr keeps for one bot. Only the two rules decide; the rest is what the host does around them: a login remembers
// the master of an owned character, an uninvite takes the master away and leaves the memory, and at a logout an owned bot
// leaves while any other bot only loses its master.
struct Alt
{
    bool owned = true;
    std::uint32_t characterBnet = 7;
    bool autonomous = false;
    int master = 0;
    int addedBy = 0;
    bool online = true;
};

Alt Added(Alt alt, Who const& adder)
{
    alt.master = adder.id;
    alt.addedBy = alt.owned ? adder.id : 0;
    return alt;
}

void Bind(Alt& alt, Who const& master)
{
    p::AddedBy const remember =
        p::AddedByAfterBind(alt.owned, master.id == 0, master.bot, master.bnet, alt.characterBnet);
    if (remember == p::AddedBy::NewMaster)
        alt.addedBy = master.id;
    else if (remember == p::AddedBy::Nobody)
        alt.addedBy = 0;
    alt.master = master.id;
}

void Uninvite(Alt& alt)
{
    alt.master = 0;
}

// True when the logout acted on the bot; false when it stays as it is.
bool Logout(Alt& alt, Who const& leaving)
{
    bool const addedAlt = p::LeavesWithAdder(alt.master == 0, alt.addedBy == leaving.id, leaving.bnet,
        alt.characterBnet, [&] { return alt.autonomous; });
    if (alt.master != leaving.id && !addedAlt)
        return false;
    alt.master = 0;
    if (alt.owned)
        alt.online = false;
    return true;
}
}

int main()
{
    // case: added_uninvited_owner_logs_out_leaves
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        Logout(alt, Owner);
        CHECK(!alt.online);
    }
    // case: second_player_invites_first_logs_out_stays
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        Bind(alt, Second);
        CHECK(alt.addedBy == 0);
        Logout(alt, Owner);
        CHECK(alt.online);
        CHECK(alt.master == Second.id);
        Uninvite(alt);
        Logout(alt, Second);
        CHECK(alt.online);
    }
    // case: second_player_had_it_owner_logs_out_later_stays (the second binding cleared the memory)
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        Bind(alt, Second);
        Uninvite(alt);
        Logout(alt, Owner);
        CHECK(alt.online);
    }
    // case: invited_again_by_owner_leaves
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        Bind(alt, Second);
        Uninvite(alt);
        Bind(alt, Owner);
        Uninvite(alt);
        Logout(alt, Owner);
        CHECK(!alt.online);
    }
    // case: a_bot_leads_for_a_while_memory_kept
    {
        Alt alt = Added(Alt{}, Owner);
        Bind(alt, RunLead);
        Uninvite(alt);
        Logout(alt, Owner);
        CHECK(!alt.online);
    }
    // case: bound_to_nobody_memory_kept
    {
        Alt alt = Added(Alt{}, Owner);
        Bind(alt, Nobody);
        Logout(alt, Owner);
        CHECK(!alt.online);
    }
    // case: another_character_of_the_owner_logs_out_stays
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        Logout(alt, OwnersOtherCharacter);
        CHECK(alt.online);
    }
    // case: hired_bot_stays (not owned, whatever its character's account is)
    {
        Alt hire;
        hire.owned = false;
        hire = Added(hire, Owner);
        Uninvite(hire);
        Bind(hire, Owner);
        CHECK(hire.addedBy == 0);
        Uninvite(hire);
        CHECK(!Logout(hire, Owner));
        CHECK(hire.online);
    }
    // case: pool_bot_stays (nobody added it, whatever its character's account is)
    {
        Alt pool;
        pool.owned = false;
        CHECK(!Logout(pool, Owner));
        CHECK(pool.online);
    }
    // case: battlenet_account_zero_stays
    {
        Who const noAccount{5, 0, false};
        Alt alt;
        alt.characterBnet = 0;
        alt = Added(alt, noAccount);
        Uninvite(alt);
        Logout(alt, noAccount);
        CHECK(alt.online);
        CHECK(p::AddedByAfterBind(true, false, false, 0, 0) == p::AddedBy::Nobody);
    }
    // case: character_of_another_account_stays
    {
        Alt alt;
        alt.characterBnet = 8;
        alt = Added(alt, Owner);
        Uninvite(alt);
        Logout(alt, Owner);
        CHECK(alt.online);
    }
    // case: autonomous_alt_stays
    {
        Alt alt = Added(Alt{}, Owner);
        Uninvite(alt);
        alt.autonomous = true;
        Logout(alt, Owner);
        CHECK(alt.online);
    }
    // case: logout_without_uninvite_is_the_old_branch (the master is the leaving player; the new rule says nothing)
    {
        CHECK(!p::LeavesWithAdder(false, true, 7, 7, [] { return false; }));
        Alt alt = Added(Alt{}, Owner);
        Logout(alt, Owner);
        CHECK(!alt.online);

        Alt hire;
        hire.owned = false;
        hire = Added(hire, Owner);
        Logout(hire, Owner);
        CHECK(hire.online);
        CHECK(hire.master == 0);
    }
    // case: autonomy_is_asked_only_when_the_bot_would_leave
    {
        int asked = 0;
        auto const autonomous = [&] { ++asked; return false; };
        CHECK(!p::LeavesWithAdder(false, true, 7, 7, autonomous));
        CHECK(!p::LeavesWithAdder(true, false, 7, 7, autonomous));
        CHECK(asked == 0);
        CHECK(p::LeavesWithAdder(true, true, 7, 7, autonomous));
        CHECK(asked == 1);
    }

    std::printf("test_added_alt: %d checks, %d failed\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
