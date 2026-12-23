#include "../../ai/playerbot/policy/quest/QuestFilterPolicy.h"
#include "../../ai/playerbot/policy/quest/QuestTravelReloadPolicy.h"

#include <cassert>
#include <iostream>
#include <set>

int main()
{
    // Retail-era quest under vanilla zone sort (e.g. Darkshore Cataclysm chain 13504, Expansion 3) must be refused.
    assert(!ai::IsVanillaOrCustomQuest(13504u, 3, true, true, "The Lady's Necklace"));
    assert(!ai::IsVanillaOrCustomQuest(13504u, 3, false, false, "The Lady's Necklace"));

    // No-giver or no-ender quest must be refused even if Expansion == 0.
    assert(!ai::IsVanillaOrCustomQuest(7961u, 0, false, true, "The Sepulcher"));
    assert(!ai::IsVanillaOrCustomQuest(91752u, 0, true, false, "Custom Re-ID"));
    assert(!ai::IsVanillaOrCustomQuest(91758u, 0, false, false, "Custom Re-ID"));

    // Forever's live-imported quests carry Expansion -2; with both spawns they are accepted.
    assert(ai::IsVanillaOrCustomQuest(97130u, -2, true, true, "Ancient Gurubashi Secrets"));
    assert(ai::IsVanillaOrCustomQuest(94449u, -2, true, true, "Call of Fire"));
    assert(ai::IsVanillaOrCustomQuest(98517u, -2, true, true, "Call of Fire"));
    assert(ai::IsVanillaOrCustomQuest(94774u, -2, true, true, "Divine Grace"));
    assert(ai::IsVanillaOrCustomQuest(97951u, -2, true, true, "Camping 101"));
    assert(ai::IsVanillaOrCustomQuest(97954u, -2, true, true, "Camping 101"));
    assert(ai::IsVanillaOrCustomQuest(98342u, -2, true, true, "The Great Cat Spirit"));
    assert(ai::IsVanillaOrCustomQuest(96899u, -2, true, true, "Bandarion Keep"));
    assert(ai::IsVanillaOrCustomQuest(96605u, -2, true, true, "The Great Outdoors"));

    // An Expansion -2 quest without a spawned giver is still refused (the spawn gate comes first).
    assert(!ai::IsVanillaOrCustomQuest(97130u, -2, false, true, "Ancient Gurubashi Secrets"));

    // Junk rows among the Expansion -2 quests are denied by title.
    assert(!ai::IsVanillaOrCustomQuest(93949u, -2, true, true, "Bugged"));
    assert(!ai::IsVanillaOrCustomQuest(96339u, -2, true, true, "Legacy Reward"));
    assert(!ai::IsVanillaOrCustomQuest(97001u, -2, true, true, "Test Quest"));
    assert(!ai::IsVanillaOrCustomQuest(97002u, -2, true, true, "[TEST] Something"));

    // "test" and "challenge" are denied as whole words only: Testament and Contest are real titles, not test rows,
    // and "Challenger of the Gods" (93521) is a real Hyjal quest, not a junk "Challenge" row.
    assert(ai::IsVanillaOrCustomQuest(97003u, -2, true, true, "Contest of Champions"));
    assert(ai::IsVanillaOrCustomQuest(97004u, -2, true, true, "Testament of the Fallen"));
    assert(ai::IsVanillaOrCustomQuest(93521u, -2, true, true, "Challenger of the Gods"));

    // A spawned starter with no spawned ender is not a travel destination either: the starter rows of both travel
    // builders call this same giver+ender gate as the pickup action, so travel cannot offer a refused quest.
    assert(!ai::IsVanillaOrCustomQuest(94774u, -2, true, false, "Divine Grace"));

    // Travel relation rows: a starter row needs the pickup eligibility; a turn-in row keeps the scope rule only, so
    // an item-started quest (no spawned giver) still walks to its reward NPC.
    assert(!ai::QuestRelationRowInTravelScope(true, true, false));
    assert(ai::QuestRelationRowInTravelScope(false, true, false));
    assert(!ai::QuestRelationRowInTravelScope(true, false, true));
    assert(ai::QuestRelationRowInTravelScope(true, true, true));
    assert(!ai::QuestRelationRowInTravelScope(false, false, true));

    // Regression (#1250): a quest reload adds, removes and re-adds the last spawned ender relation of an existing spawned
    // NPC, and the travel starter destination follows each reload without a restart. One built travel cache stays alive; the
    // reload goes through the production sequence (ai::ReloadQuestEligibilityAndTravel -> ai::RefreshQuestTravelStages), the
    // same templates TbScripts.cpp and RefreshQuestTravel() call. A stale cache fails the assertions below.
    {
        std::set<std::uint32_t> enderNpcs;   // creature_questender rows for quest 94774 (the giver always has its spawn)
        bool pickupEligible = false;         // the eligibility sets (RebuildQuestEligibility)
        bool relationStarter = false;        // the travel relation map row (RebuildQuestRelations)
        bool destinationStarter = false;     // the built quest destination (RefreshQuestDestinations)

        auto rebuildEligibility = [&] { pickupEligible = ai::IsVanillaOrCustomQuest(94774u, -2, true, !enderNpcs.empty(), "Divine Grace"); };
        auto rebuildRelations = [&]
        {
            relationStarter = ai::QuestRelationRowInTravelScope(true, ai::QuestInBotScope(94774u, -2, "Divine Grace"), pickupEligible);
        };
        auto refreshDestinations = [&] { destinationStarter = relationStarter; };
        auto reload = [&]
        {
            ai::ReloadQuestEligibilityAndTravel(true, rebuildEligibility,
                [&] { ai::RefreshQuestTravelStages(rebuildRelations, refreshDestinations); }, [&] { pickupEligible = false; });
        };

        reload();                            // built with no ender
        assert(!destinationStarter);
        enderNpcs.insert(4001u);             // the ender relation is added, then the quest reload runs
        reload();
        assert(destinationStarter);
        enderNpcs.erase(4001u);              // the last ender relation is removed
        reload();
        assert(!destinationStarter);
        enderNpcs.insert(4001u);             // and added again
        reload();
        assert(destinationStarter);
    }

    // Vanilla Expansion == 0 with spawned giver and ender is accepted, even with a test-like title:
    // the deny list is Expansion -2 only.
    assert(ai::IsVanillaOrCustomQuest(783u, 0, true, true, "A Threat Within"));
    assert(ai::IsVanillaOrCustomQuest(1000u, 0, true, true, "Test of Faith"));

    // Forever custom re-ID bands (91xxx / 99xxx) with spawned giver and ender are accepted.
    assert(ai::IsVanillaOrCustomQuest(91750u, 1, true, true, "Custom Re-ID"));
    assert(ai::IsVanillaOrCustomQuest(99001u, 0, true, true, "Custom Re-ID"));

    // The deny words, case-insensitively, and the whole-word test rule.
    assert(ai::IsDeniedForeverQuest(1u, "Bugged"));
    assert(ai::IsDeniedForeverQuest(1u, "[PH] Placeholder Name"));
    assert(ai::IsDeniedForeverQuest(1u, "Legacy Reward"));
    assert(ai::IsDeniedForeverQuest(1u, "The Challenge"));
    assert(!ai::IsDeniedForeverQuest(93521u, "Challenger of the Gods"));
    assert(ai::IsDeniedForeverQuest(1u, "ZZOLD Old Quest"));
    assert(ai::IsDeniedForeverQuest(1u, "Unused Quest"));
    assert(ai::IsDeniedForeverQuest(1u, "Deprecated Quest"));
    assert(ai::IsDeniedForeverQuest(1u, "[DNT] Do Not Translate"));
    assert(ai::IsDeniedForeverQuest(1u, "NYI Content"));
    assert(ai::IsDeniedForeverQuest(1u, "test quest"));
    assert(ai::IsDeniedForeverQuest(1u, "A Test"));
    assert(!ai::IsDeniedForeverQuest(1u, "Contest of Champions"));
    assert(!ai::IsDeniedForeverQuest(1u, "Testament of the Fallen"));
    assert(!ai::IsDeniedForeverQuest(1u, "Ancient Gurubashi Secrets"));

    // QuestInBotScope mirrors the combined rule without the spawn gate.
    assert(ai::QuestInBotScope(97130u, -2, "Ancient Gurubashi Secrets"));
    assert(ai::QuestInBotScope(94449u, -2, "Call of Fire"));
    assert(!ai::QuestInBotScope(93949u, -2, "Bugged"));
    assert(!ai::QuestInBotScope(96339u, -2, "Legacy Reward"));
    assert(!ai::QuestInBotScope(97001u, -2, "Test Quest"));
    assert(ai::QuestInBotScope(97003u, -2, "Contest of Champions"));
    assert(ai::QuestInBotScope(93521u, -2, "Challenger of the Gods"));
    assert(!ai::QuestInBotScope(93521u, -2, "Challenge"));
    assert(ai::QuestInBotScope(783u, 0, "A Threat Within"));
    assert(ai::QuestInBotScope(1000u, 0, "Test of Faith"));
    assert(!ai::QuestInBotScope(13504u, 3, "The Lady's Necklace"));
    assert(ai::QuestInBotScope(91750u, 1, "Custom Re-ID"));
    assert(ai::QuestInBotScope(99001u, 0, "Custom Re-ID"));

    // Title deduplication: custom re-ID wins over non-custom copy.
    assert(ai::PreferQuestByTitle(91750u, 13504u));
    assert(!ai::PreferQuestByTitle(13504u, 91750u));
    assert(ai::PreferQuestByTitle(783u, 1000u));

    // Bounded drop rule: unresolvable item objective must be dropped after bound, not worked forever.
    assert(!ai::ShouldDropUnresolvableQuest(0u, 10u));
    assert(!ai::ShouldDropUnresolvableQuest(9u, 10u));
    assert(ai::ShouldDropUnresolvableQuest(10u, 10u));
    assert(ai::ShouldDropUnresolvableQuest(15u, 10u));

    // #1301: a search whose purposes include a quest one, or all of them, never runs on a worker.
    assert(!ai::TravelSearchMayUseWorker(true, 0u));
    for (unsigned bit = 0; bit < 6; ++bit)
        assert(!ai::TravelSearchMayUseWorker(true, 1u << bit));
    assert(!ai::TravelSearchMayUseWorker(true, (1u << 5) | (1u << 6)));
    assert(ai::TravelSearchMayUseWorker(true, 1u << 6));
    assert(!ai::TravelSearchMayUseWorker(false, 1u << 6));

    std::cout << "test_quest_filter: PASS\n";
    return 0;
}
