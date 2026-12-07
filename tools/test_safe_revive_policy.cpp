#include "../ai/playerbot/policy/death/SafeRevivePolicy.h"

#include <cstdio>
#include <cstdlib>

using namespace TortoiseBots;

static int checks = 0;
#define CHECK(cond) do { ++checks; if (!(cond)) { std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); std::exit(1); } } while (0)

int main()
{
    CHECK(DecideSafeRevive(0, false) == SafeReviveDecision::Revive);
    CHECK(DecideSafeRevive(0, true) == SafeReviveDecision::Revive);
    CHECK(DecideSafeRevive(1, true) == SafeReviveDecision::MoveToSafePoint);
    CHECK(DecideSafeRevive(5, false) == SafeReviveDecision::SpiritHealer);

    CHECK(!SafeReviveWaitExpired(0, 999999999u));
    CHECK(!SafeReviveWaitExpired(1000, 1000));
    CHECK(!SafeReviveWaitExpired(1000, 1000 + SAFE_REVIVE_MAX_WAIT_MS - 1));
    CHECK(SafeReviveWaitExpired(1000, 1000 + SAFE_REVIVE_MAX_WAIT_MS));
    // world timer wrap
    CHECK(SafeReviveWaitExpired(0xFFFFFF00u, 0xFFFFFF00u + SAFE_REVIVE_MAX_WAIT_MS));

    // A revive on a quiet spot stays put; any hostile that would aggro there
    // sends the fresh bot walking out before normal AI resumes.
    CHECK(!ShouldEscapeReviveSpot(0));
    CHECK(ShouldEscapeReviveSpot(1));
    CHECK(ShouldEscapeReviveSpot(4));
    CHECK(kReviveEscapeYd > 0.0f);

    // A revive point is only judged when it could be surveyed: in sight, or
    // far away with its grid loaded (an unloaded grid reads exactly like a
    // quiet one, which is how Flame Crest's soldiers stayed invisible).
    CHECK(ReviveSpotScanTrusted(true, false));
    CHECK(ReviveSpotScanTrusted(true, true));
    CHECK(ReviveSpotScanTrusted(false, true));
    CHECK(!ReviveSpotScanTrusted(false, false));

    // Static spawn data answers for a point no live grid can read. A hostile
    // spawn on the point (Flame Crest's four Blackrock Soldiers on the healer)
    // is trusted-hostile even when the grid query saw nothing; a clean point is
    // only a walk target when a spirit healer is spawned there too.
    CHECK(JudgeSpawnYard(1, true) == SpawnYardVerdict::Hostile);
    CHECK(JudgeSpawnYard(4, true) == SpawnYardVerdict::Hostile);
    CHECK(JudgeSpawnYard(4, false) == SpawnYardVerdict::Hostile);
    CHECK(JudgeSpawnYard(0, true) == SpawnYardVerdict::ReviveTarget);
    CHECK(JudgeSpawnYard(0, false) == SpawnYardVerdict::Unknown);
    CHECK(kSpawnAggroScanYd >= 45.0f);
    CHECK(kSpawnAggroScanYd < kNextGraveyardSearchYd);

    // A quiet graveyard is used as picked.
    CHECK(ChooseGraveyardRevive(0, true, 0, false) == GraveyardReviveChoice::ReviveHere);
    CHECK(ChooseGraveyardRevive(0, false, 9, true) == GraveyardReviveChoice::ReviveHere);
    // A hostile graveyard prefers a quiet body, whether or not a yard is found.
    CHECK(ChooseGraveyardRevive(1, true, 0, true) == GraveyardReviveChoice::CorpseRun);
    CHECK(ChooseGraveyardRevive(4, true, 0, false) == GraveyardReviveChoice::CorpseRun);
    // A hostile graveyard and a hostile body walk to the next quiet yard.
    CHECK(ChooseGraveyardRevive(1, true, 2, true) == GraveyardReviveChoice::NextGraveyard);
    CHECK(ChooseGraveyardRevive(1, false, 0, true) == GraveyardReviveChoice::NextGraveyard);
    // No quiet body and no quiet yard: the body is still shorter and safer
    // than reviving on the pack.
    CHECK(ChooseGraveyardRevive(1, true, 2, false) == GraveyardReviveChoice::CorpseRun);
    // The body's safe-revive wait is spent: revive where it is and let the
    // escape walk take the bot out (a quiet body is still preferred).
    CHECK(ChooseGraveyardRevive(1, true, 2, false, true) == GraveyardReviveChoice::ReviveHere);
    CHECK(ChooseGraveyardRevive(1, true, 0, false, true) == GraveyardReviveChoice::CorpseRun);
    CHECK(ChooseGraveyardRevive(1, true, 2, true, true) == GraveyardReviveChoice::NextGraveyard);
    // No body on this map: the hostile yard is the only revive point.
    CHECK(ChooseGraveyardRevive(1, false, 0, false) == GraveyardReviveChoice::ReviveHere);
    CHECK(ChooseGraveyardRevive(1, false, 0, false, true) == GraveyardReviveChoice::ReviveHere);

    CHECK(kNextGraveyardSearchYd > kGraveyardMinSeparationYd);
    CHECK(kGraveyardMinSeparationYd > 0.0f);
    CHECK(kReviveAggroScanYd >= 45.0f);

    std::printf("test_safe_revive_policy: %d checks passed\n", checks);
    return 0;
}
