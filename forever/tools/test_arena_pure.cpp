// Standalone test of the #902 arena judge (forever/src/host/cmd/TbArenaPure.h):
//   g++ -std=c++17 -O1 -Wall -Wextra -I. forever/tools/test_arena_pure.cpp -o /tmp/test_arena_pure && /tmp/test_arena_pure
#include "forever/src/host/cmd/TbArenaPure.h"

#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace ar = TortoiseBots::arena;

static int g_checks = 0, g_fail = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)

int main()
{
    CHECK(ar::BotRefusal(false, false, false, false, "bot-name") == "unknown-bot");
    CHECK(ar::BotRefusal(true, false, false, false, "bot-name") == "not-in-world");
    CHECK(ar::BotRefusal(true, true, false, false, "bot-name") == "not-a-bot");
    CHECK(ar::BotRefusal(true, true, true, false, "bot-name") ==
        "no-engine the bot has no running engine (`.tb engine bot-name on`)");
    CHECK(ar::BotRefusal(true, true, true, true, "bot-name").empty());

    // A fight in progress stays running.
    CHECK(ar::Judge(false, 1, 5000, 0) == ar::Outcome::Running);
    // The bot's death ends it, even with every spawn dead in the same update.
    CHECK(ar::Judge(true, 0, 5000, 0) == ar::Outcome::Died);
    CHECK(ar::Judge(true, 2, 5000, 0) == ar::Outcome::Died);
    // Every spawn dead: won.
    CHECK(ar::Judge(false, 0, 5000, 0) == ar::Outcome::Won);
    // The clock runs out with a spawn alive.
    CHECK(ar::Judge(false, 1, ar::kTimeoutMs, 0) == ar::Outcome::Timeout);
    CHECK(ar::Judge(false, 1, ar::kTimeoutMs - 1, 0) == ar::Outcome::Running);
    // No contact for the broke window: the bot ran or the spawns evaded.
    CHECK(ar::Judge(false, 1, 30000, ar::kBrokeMs) == ar::Outcome::Broke);
    CHECK(ar::Judge(false, 1, 30000, ar::kBrokeMs - 1) == ar::Outcome::Running);
    // A win beats the clock and the broke window.
    CHECK(ar::Judge(false, 0, ar::kTimeoutMs, ar::kBrokeMs) == ar::Outcome::Won);

    // Contact: either side naming the other is a fight, and so is the bot's living pet in either direction —
    // the ranged kit switch drops the hunter's own victim, so a pet tank is what keeps a shooting fight alive.
    {
        ar::ContactState s;
        CHECK(!ar::IsFightContact(s));
        s.botVictimIsSpawn = true;
        CHECK(ar::IsFightContact(s));
        s = {};
        s.spawnVictimIsBot = true;
        CHECK(ar::IsFightContact(s));
        s = {};
        s.petAlive = true;
        s.petVictimIsSpawn = true;
        CHECK(ar::IsFightContact(s));
        s = {};
        s.petAlive = true;
        s.spawnVictimIsPet = true;
        CHECK(ar::IsFightContact(s));
        // A dead pet is not contact, whichever direction its stale victim field points.
        s = {};
        s.petVictimIsSpawn = true;
        CHECK(!ar::IsFightContact(s));
        s = {};
        s.spawnVictimIsPet = true;
        CHECK(!ar::IsFightContact(s));
    }

    // A bot mid far teleport is not found in the world: on the way for at most 20 s, then gone. A bot that logged out, or that
    // is off the world without a teleport, is gone at once.
    CHECK(ar::kAwayTimeoutMs == 20000);
    CHECK(ar::kAwayTimeoutMs < ar::kTravelTimeoutMs);
    CHECK(ar::StillOnTheWay(true, true, 0));
    CHECK(ar::StillOnTheWay(true, true, ar::kAwayTimeoutMs - 1));
    CHECK(!ar::StillOnTheWay(true, true, ar::kAwayTimeoutMs));
    CHECK(!ar::StillOnTheWay(false, false, 0));
    CHECK(!ar::StillOnTheWay(true, false, 0));

    CHECK(std::strcmp(ar::OutcomeName(ar::Outcome::Won), "won") == 0);
    CHECK(std::strcmp(ar::OutcomeName(ar::Outcome::Broke), "broke") == 0);
    CHECK(std::strcmp(ar::OutcomeName(ar::Outcome::Gone), "gone") == 0);
    CHECK(std::strcmp(ar::OutcomeName(ar::Outcome::Running), "running") == 0);

    // The command words: bot, entry, then an optional count and level= in either order.
    {
        ar::Args a = ar::ParseArgs({ "Bot", "1234" });
        CHECK(a.ok);
        CHECK(a.bot == "Bot" && a.entry == 1234 && a.count == 1 && a.level == 0);

        a = ar::ParseArgs({ "Bot", "1234", "5", "level=60" });
        CHECK(a.ok && a.count == 5 && a.level == 60);

        a = ar::ParseArgs({ "Bot", "1234", "level=60", "3" });
        CHECK(a.ok && a.count == 3 && a.level == 60);
    }
    CHECK(!ar::ParseArgs({}).ok);
    CHECK(!ar::ParseArgs({ "Bot" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "0" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "0" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "6" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "1", "2" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "level=" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "level=0" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "level=256" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "1234", "level=60", "level=60" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "12x4" }).ok);

    // Dummy bench command form: `.tb arena <bot> dummy [seconds=60] [level=63] [fightback=0|1]`.
    {
        ar::Args d = ar::ParseArgs({ "Bot", "dummy" });
        CHECK(d.ok && d.dummy && d.seconds == 60 && d.level == 63 && !d.fightBack && d.count == 1);

        d = ar::ParseArgs({ "Bot", "Dummy", "level=60", "seconds=120", "fightback=1" });
        CHECK(d.ok && d.dummy && d.seconds == 120 && d.level == 60 && d.fightBack);

        d = ar::ParseArgs({ "Bot", "dummy", "seconds=10", "level=63" });
        CHECK(d.ok && d.dummy && d.seconds == 10 && d.level == 63);
    }
    CHECK(!ar::ParseArgs({ "Bot", "dummy", "seconds=9" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "dummy", "seconds=601" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "dummy", "seconds=60", "seconds=60" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "dummy", "fightback=2" }).ok);
    CHECK(!ar::ParseArgs({ "Bot", "dummy", "bogus" }).ok);

    {
        ar::Args const group = ar::ParseArgs({ "group", "BotA,BotB", "dummy" });
        CHECK(group.ok && group.dummy && group.seconds == 60 && group.level == 63 && !group.fightBack);
        CHECK((group.groupBots == std::vector<std::string>{ "BotA", "BotB" }));
        CHECK(ar::ParseArgs({ "GROUP", "BotA,BotB", "DUMMY", "10" }).ok);
        CHECK(ar::ParseArgs({ "group", "BotA,BotB", "dummy", "600" }).seconds == 600);
        CHECK(ar::ParseArgs({ "group", "A,B,C,D,E,F,G,H,I,J", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "A,B,C,D,E,F,G,H,I,J,K", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,,BotB", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB,", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,bota", "dummy" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB", "1234" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB", "dummy", "9" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB", "dummy", "601" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB", "dummy", "seconds=60" }).ok);
        CHECK(!ar::ParseArgs({ "group", "BotA,BotB", "dummy", "60", "level=63" }).ok);
        CHECK(ar::ParseArgs({ "Group", "dummy" }).ok);
        CHECK(ar::ParseArgs({ "Group", "1234" }).ok);
    }

    // The result line's strings.
    CHECK(ar::KitText("tank assist, heal, frost") == "tank_assist,heal,frost");
    CHECK(ar::KitText("(none)") == "");
    CHECK(ar::KitText("") == "");
    CHECK(ar::KitText(" single ") == "single");
    CHECK(ar::NameWithUnderscores("Angry Earth Elemental") == "Angry_Earth_Elemental");

    {
        std::map<std::uint32_t, std::uint32_t> casts;
        CHECK(ar::CastsText(casts) == "");
        casts[133] = 2;
        casts[12294] = 1;
        CHECK(ar::CastsText(casts) == "133:2;12294:1");
    }

    CHECK(ar::HealthPct(50, 100) == 50);
    CHECK(ar::HealthPct(100, 100) == 100);
    CHECK(ar::HealthPct(0, 100) == 0);
    CHECK(ar::HealthPct(10, 0) == 0);
    CHECK(ar::HealthPct(200, 100) == 100);

    // The GM Island grid: 50 yd spacing, 200 yd radius, 49 points (corners are outside the circle).
    {
        std::vector<ar::Spot> spots = ar::GridSpots(1000.0f, 2000.0f);
        CHECK(spots.size() == 49);
        bool centre = false, inside = true;
        for (ar::Spot const& s : spots)
        {
            float const dx = s.x - 1000.0f, dy = s.y - 2000.0f;
            inside = inside && (dx * dx + dy * dy <= ar::kSlotRadiusYd * ar::kSlotRadiusYd);
            centre = centre || (dx == 0.0f && dy == 0.0f);
        }
        CHECK(centre);
        CHECK(inside);
        CHECK(ar::GridSpots(0.0f, 0.0f, 0.0f).empty());
    }

    // The login rule for a bot left on the training island: only our own free pool bot, standing within 260 yd of the centre on
    // the arena's map, with no fight recorded for it and no master goes to its homebind. RED on the old code: SendHomeAtLogin
    // took a stored record's presence and an "island map" flag; there was no island distance, master or player's-character case.
    {
        struct LoginCase
        {
            char const* name;
            std::uint32_t mapId;
            float x;
            float y;
            bool poolBot;
            bool fightRunning;
            bool hasMaster;
            bool expected;
        };
        LoginCase const cases[] = {
            { "on the island", 1, 16226.0f, 16257.0f, true, false, false, true },
            { "island edge", 1, 16226.0f + 260.0f, 16257.0f, true, false, false, true },
            { "elsewhere on the same map", 1, 0.0f, 0.0f, true, false, false, false },
            { "other map at the island point", 0, 16226.0f, 16257.0f, true, false, false, false },
            { "with a master", 1, 16226.0f, 16257.0f, true, false, true, false },
            { "with a running fight", 1, 16226.0f, 16257.0f, true, true, false, false },
            { "player's own character", 1, 16226.0f, 16257.0f, false, false, false, false },
        };
        for (LoginCase const& c : cases)
        {
            ar::LoginHomeFacts facts;
            facts.poolBot = c.poolBot;
            facts.mapId = c.mapId;
            facts.x = c.x;
            facts.y = c.y;
            facts.fightRunning = c.fightRunning;
            facts.hasMaster = c.hasMaster;
            bool const got = ar::SendHomeAtLogin(facts);
            if (got != c.expected)
                std::printf("FAIL login case %s: got %d expected %d\n", c.name, got ? 1 : 0, c.expected ? 1 : 0);
            CHECK(got == c.expected);
        }
        CHECK(ar::OnTrainingIsland(1, 16226.0f + 260.0f, 16257.0f));
        CHECK(!ar::OnTrainingIsland(1, 16226.0f + 261.0f, 16257.0f));
        CHECK(!ar::OnTrainingIsland(0, 16226.0f, 16257.0f));
    }

    std::printf("%s: %d checks, %d failed\n", g_fail ? "FAIL" : "PASS", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
