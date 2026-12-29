#include "../ai/playerbot/policy/combat/AreaPackPolicy.h"
#include "../ai/playerbot/policy/combat/AreaCheckHoldPolicy.h"
#include "../ai/playerbot/BossTacticsPolicy.h"
#include "../ai/playerbot/ThreatCapPolicy.h"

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
    using Holder = AreaPackHolder;
    std::vector<AreaPackUnit> enemies;
    for (int i = 0; i < 8; ++i)
        enemies.push_back({{float(i - 4), 0.0f, 0.0f}, 0.0f, Holder::Tank, true});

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
    enemies[4].holder = Holder::Loose;
    CHECK(find({{{0.0f, 0.0f, 0.0f}, 13.0f}}).refusal == Refusal::Control);
    enemies[4].holder = Holder::Tank;

    enemies.back().holder = Holder::Loose;
    auto const edge = find({{{4.0f, 0.0f, 0.0f}, 13.0f}});
    CHECK(edge.refusal == Refusal::None && edge.count >= 3);
    CHECK((AreaPackDistance(edge.point, {4.0f, 0.0f, 0.0f}) > 13.0f));
    enemies.back().holder = Holder::Tank;
    CHECK(find({}, {{-4, 1, 0}, {-1, 1, 0}, {2, 1, 0}, {-4, -1, 0}, {-1, -1, 0}, {2, -1, 0}})
        .refusal == Refusal::Idle);

    for (auto& enemy : enemies)
        enemy.position = {};
    enemies.back().holder = Holder::Loose;
    CHECK(find({}).refusal == Refusal::Loose);

    struct HoldCase
    {
        Holder holder;
        std::size_t heldCount;
        float healthPct;
        std::size_t tankCount;
        bool botLed;
        Refusal refusal;
        std::size_t count;
    };
    HoldCase const holdCases[] = {
        {Holder::Pet, 4, 80, 0, false, Refusal::None, 4},
        {Holder::Player, 3, 80, 0, false, Refusal::None, 3},
        {Holder::Player, 3, 50, 0, false, Refusal::Loose, 0},
        {Holder::Player, 3, 40, 0, false, Refusal::Loose, 0},
        {Holder::Loose, 3, 80, 0, false, Refusal::Loose, 0}, // Healer or damage bot.
        {Holder::Player, 2, 80, 3, false, Refusal::Loose, 0},
        {Holder::Pet, 1, 80, 2, false, Refusal::None, 3},
        {Holder::Pet, 4, 80, 0, true, Refusal::Loose, 0},
        {Holder::Player, 3, 80, 0, true, Refusal::Loose, 0},
        {Holder::Tank, 3, 40, 0, true, Refusal::None, 3},
    };
    for (auto const& row : holdCases)
    {
        enemies.assign(row.tankCount, {{}, 0.0f, Holder::Tank, true});
        bool const held = AreaPackHeld(row.holder, row.botLed, row.heldCount, row.healthPct);
        enemies.insert(enemies.end(), row.heldCount, {{}, 0.0f, held ? row.holder : Holder::Loose, true});
        auto const plan = find({});
        CHECK(plan.refusal == row.refusal && plan.count == row.count);
    }

    struct ThreatCase
    {
        Holder holder;
        float botThreat;
        float holderThreat;
        float tankThreat;
        std::uint8_t expectedPct;
    };
    ThreatCase const threatCases[] = {
        {Holder::Pet, 40, 100, 0, 40},
        {Holder::Pet, 50, 100, 0, 50},
        {Holder::Pet, 60, 100, 0, 60},
        {Holder::Pet, 40, 0, 100, 100},
        {Holder::Player, 40, 100, 10, 40},
        {Holder::Player, 60, 100, 200, 60},
        {Holder::Tank, 60, 100, 200, 30},
        {Holder::Tank, 0, 0, 0, 100},
    };
    for (auto const& row : threatCases)
    {
        float const reference = AreaPackUsesHolderThreat(row.holder) ? row.holderThreat : row.tankThreat;
        CHECK(ThreatPctOf(row.botThreat, reference, true, false) == row.expectedPct);
    }

    struct LinkedCase
    {
        bool active;
        int partnerHealth;
        float heldPosition;
        Refusal refusal;
        std::size_t count;
    };
    LinkedCase const linkedCases[] = {
        {false, 80, 0, Refusal::None, 4},
        {true, 20, 0, Refusal::None, 4},
        {true, 80, 0, Refusal::Control, 0},
        {true, 80, 30, Refusal::None, 3},
    };
    for (auto const& row : linkedCases)
    {
        std::vector<LinkedMember> const members{{1, 100, 20, true, true}, {2, 101, row.partnerHealth, true, true}};
        CHECK(!AreaLinkedDeathHeld(row.active, 25, members, 3));
        bool const protectedMember = AreaLinkedDeathHeld(row.active, 25, members, 1);
        enemies.assign(4, {{}, 0.0f, Holder::Tank, true});
        enemies.back().position.x = row.heldPosition;
        enemies.back().damageable = !protectedMember;
        std::vector<AreaPackCircle> control;
        if (protectedMember)
            control.push_back({enemies.back().position, 10.0f});
        auto const plan = find(control);
        CHECK(plan.refusal == row.refusal && plan.count == row.count);
    }

    // AiPlayerbot.DungeonRunLooseTrash: a loose normal enemy the key's rule lets through is a target and refuses no point.
    DungeonRunLooseTrashFacts trash;
    trash.keyOn = trash.botLedDungeon = trash.damageDealer = trash.normalRank = trash.victimIsLivingGroupMember = true;
    auto looseEnemy = [](DungeonRunLooseTrashFacts const& facts)
    {
        AreaPackHolder const holder = DungeonRunLooseTrashIgnores(facts, true) ? Holder::LooseTrash : Holder::Loose;
        return AreaPackUnit{{}, 0.0f, holder, true};
    };
    enemies.assign(5, looseEnemy(trash));
    auto const loosePack = find({});
    CHECK(loosePack.refusal == Refusal::None && loosePack.count == 5);
    DungeonRunLooseTrashFacts keyOff = trash;
    keyOff.keyOn = false;
    enemies.assign(5, looseEnemy(keyOff));
    CHECK(find({}).refusal == Refusal::Loose && find({}).count == 0);
    DungeonRunLooseTrashFacts elite = trash;
    elite.eliteOrBoss = true;
    enemies.assign(4, looseEnemy(trash));
    enemies.push_back(looseEnemy(elite));
    CHECK(find({}).refusal == Refusal::Loose);
    DungeonRunLooseTrashFacts hurt = trash; // the caster is their victim and below medium health
    hurt.victimIsHurtBot = true;
    enemies.assign(5, looseEnemy(hurt));
    CHECK(find({}).refusal == Refusal::Loose);
    enemies.assign(3, {{}, 0.0f, Holder::Tank, true});
    enemies.insert(enemies.end(), 2, looseEnemy(trash));
    auto const mixed = find({});
    CHECK(mixed.refusal == Refusal::None && mixed.count == 5);
    enemies.assign(2, looseEnemy(trash));
    CHECK(find({}).refusal == Refusal::Count);
    // The tank does not hold a loose one: its threat reading is not used, so it cannot stop the spell.
    CHECK(!AreaPackReadsThreat(Holder::LooseTrash) && !AreaPackUsesHolderThreat(Holder::LooseTrash));
    CHECK(!AreaPackReadsThreat(Holder::Loose));
    CHECK(AreaPackReadsThreat(Holder::Tank) && AreaPackReadsThreat(Holder::Pet) && AreaPackReadsThreat(Holder::Player));
    enemies.assign(8, {{}, 0.0f, Holder::Tank, true});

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
