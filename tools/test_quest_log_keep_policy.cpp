#include "../ai/playerbot/policy/loot/QuestLogKeepPolicy.h"
#include "../ai/playerbot/policy/loot/QuestSourceItemPolicy.h"

#include <cstdlib>
#include <iostream>

#define CHECK(x) do { \
    if (!(x)) { \
        std::cerr << "Assertion failed at line " << __LINE__ << ": " #x "\n"; \
        std::exit(1); \
    } \
} while (0)

int main()
{
    std::cout << "Starting TortoiseBots quest-log keep policy tests...\n";

    // A quest still waiting for its turn-in keeps stock whether its objectives are
    // unfinished or finished; a rewarded quest asks for nothing.
    CHECK(ai::QuestAwaitsTurnIn(/*inLog*/true, /*incomplete*/true, /*complete*/false, /*rewarded*/false));
    CHECK(ai::QuestAwaitsTurnIn(true, false, true, false));
    CHECK(!ai::QuestAwaitsTurnIn(true, false, true, true));
    CHECK(!ai::QuestAwaitsTurnIn(true, false, false, false));
    CHECK(!ai::QuestAwaitsTurnIn(false, true, false, false));
    std::cout << "  [PASS] incomplete and complete-not-rewarded quests await a turn-in\n";

    // An incomplete quest needs 5 and the bot holds 8 in one stack: only the 3 above
    // the count may leave.
    CHECK(ai::QuestStockSellCount(/*startsQuest*/false, /*held*/8, /*stack*/8, /*needed*/5) == 3);
    std::cout << "  [PASS] an incomplete quest needing 5 of 8 sells at most 3\n";

    // The rule before the fix consulted only an incomplete quest, so a complete quest
    // waiting for its reward left its whole stack sellable. The new rule keeps it.
    auto OldSellCount = [](bool incomplete, uint32_t stack)
    {
        return incomplete ? 0u : stack;
    };
    CHECK(OldSellCount(/*incomplete*/false, /*stack*/5) == 5);
    CHECK(ai::QuestStockSellCount(false, 5, 5, 5) == 0);
    std::cout << "  [PASS] BEFORE sold the 5 a completed quest needed; AFTER keeps all 5\n";

    // A rewarded quest leaves no need, so the whole stack is sellable.
    CHECK(ai::QuestStockSellCount(false, 8, 8, 0) == 8);
    std::cout << "  [PASS] a rewarded quest leaves its stock sellable\n";

    // A quest-starting item is never vendor trash, however many the bot holds.
    CHECK(ai::QuestStockSellCount(/*startsQuest*/true, 8, 8, 0) == 0);
    std::cout << "  [PASS] a quest-starting item is kept\n";

    // Surplus is counted across the bags, not per copy: of 8 held in two stacks of 4,
    // one stack can take the 3 over the need and the rest stays.
    CHECK(ai::QuestStockSellCount(false, 8, 4, 5) == 3);
    CHECK(ai::QuestStockSellCount(false, 5, 4, 5) == 0);
    std::cout << "  [PASS] the count is per stack, not any single copy\n";

    // A source item keeps the unique maximum first, else the quest's count, else one stack.
    CHECK(ai::QuestSourceItemKeepCount(/*maxCount*/1, /*reqSourceCount*/0, /*stackable*/1) == 1);
    CHECK(ai::QuestSourceItemKeepCount(0, 3, 5) == 3);
    CHECK(ai::QuestSourceItemKeepCount(0, 0, 5) == 5);
    std::cout << "  [PASS] a source item keeps the count the quest log needs\n";

    // Two waiting quests need the same item: one as its turn-in item (3), one as its
    // source item (its ReqSourceCount 5). The log keeps 8, the sum, not 5.
    {
        std::uint32_t const requiredQuest = ai::QuestKeepAsk(0,
            ai::QuestItemObjectiveKeep(/*itemId*/6001, /*objectiveItemId*/6001, /*amount*/3));
        std::uint32_t const sourceQuest = ai::QuestKeepAsk(0,
            ai::QuestSourceItemKeepCount(/*maxCount*/0, /*reqSourceCount*/5, /*stackable*/20));
        std::uint32_t const asks[] = {requiredQuest, sourceQuest};
        CHECK(ai::QuestLogKeepSum(asks, asks + 2) == 8);
    }
    std::cout << "  [PASS] two waiting quests add their asks for the same item\n";

    // A quest with six item objectives: the sixth item is kept too. The core stores
    // objectives as an open list, so no fixed count may stop the walk.
    {
        std::uint32_t const itemIds[6] = {7001, 7002, 7003, 7004, 7005, 6001};
        std::uint32_t const amounts[6] = {1, 1, 1, 1, 1, 4};
        std::uint32_t questAsk = 0;
        for (int i = 0; i < 6; ++i)
            questAsk = ai::QuestKeepAsk(questAsk,
                ai::QuestItemObjectiveKeep(/*itemId*/6001, itemIds[i], amounts[i]));
        CHECK(questAsk == 4);
    }
    std::cout << "  [PASS] the sixth item objective is kept\n";

    std::cout << "All quest-log keep policy tests passed.\n";
    return 0;
}
