#include "../ai/playerbot/policy/combat/AreaPackPolicy.h"
#include "../ai/playerbot/policy/combat/AreaCheckHoldPolicy.h"

#include <cstdlib>
#include <iostream>
#include <vector>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
    using namespace ai;
    using Refusal = AreaPackRefusal;
    std::vector<AreaPackUnit> enemies;
    for (int i = 0; i < 8; ++i)
        enemies.push_back({{float(i - 4), 0.0f, 0.0f}, 0.0f, true, true});

    auto find = [&](std::vector<AreaPackCircle> const& cc, std::vector<AreaPackPoint> const& idle = {})
    {
        return FindAreaPack(enemies, cc, 8.0f, [](AreaPackPoint&) { return true; },
            [&](AreaPackPoint const& point)
            {
                for (auto const& sheep : cc)
                    if (AreaPackDistance(point, sheep.center) <= sheep.radius)
                        return Refusal::Control;
                for (auto const& sleeping : idle)
                {
                    AreaEnemyFacts facts;
                    facts.horizontalDistance = AreaPackDistance(point, sleeping);
                    if (UninvolvedEnemyInReach(facts, 10.0f))
                        return Refusal::Idle;
                }
                return Refusal::None;
            });
    };

    auto const packed = find({});
    CHECK(packed.refusal == Refusal::None && packed.count == 8);
    enemies[4].tankHeld = false;
    CHECK(find({{{0.0f, 0.0f, 0.0f}, 13.0f}}).refusal == Refusal::Control);
    enemies[4].tankHeld = true;

    enemies.back().tankHeld = false;
    auto const edge = find({{{4.0f, 0.0f, 0.0f}, 13.0f}});
    CHECK(edge.refusal == Refusal::None && edge.count >= 3);
    CHECK((AreaPackDistance(edge.point, {4.0f, 0.0f, 0.0f}) > 13.0f));
    enemies.back().tankHeld = true;
    CHECK(find({}, {{-4, 1, 0}, {-1, 1, 0}, {2, 1, 0}, {-4, -1, 0}, {-1, -1, 0}, {2, -1, 0}})
        .refusal == Refusal::Idle);

    for (auto& enemy : enemies)
        enemy.position = {};
    enemies.back().tankHeld = false;
    CHECK(find({}).refusal == Refusal::Loose);

    CHECK(AreaPackPowerRefusal(299, 300) == Refusal::Mana);
    CHECK(AreaPackPowerRefusal(300, 300) == Refusal::None);
    std::time_t lastCheck = 10;
    CHECK(!TriggerCheckDue(lastCheck, 12, 2, AreaCheckHeld(true, 0)));
    CHECK(lastCheck == 10);
    CHECK(TriggerCheckDue(lastCheck, 12, 2, AreaCheckHeld(false, 0)));

    CHECK(!UsesTankAreaPack(true, false, false, enemies.size()));
    CHECK(UsesTankAreaPack(true, false, true, enemies.size()));
    enemies.resize(2);
    CHECK(find({}).refusal == Refusal::Count);
    CHECK(!UsesTankAreaPack(true, false, true, enemies.size()));
    CHECK(!UsesTankAreaPack(true, true, true, 8));

    std::cout << "area pack policy tests passed\n";
}
