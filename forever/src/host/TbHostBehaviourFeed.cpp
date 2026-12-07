// The bot AI's death bookkeeping on ForeverCore: see host/TbHostBehaviourFeed.h. Built only with TORTOISEBOTS_SLICE1
// (CMakeLists.txt): the AI that owns the two fields does not exist in the option-OFF build.
#include "host/TbHostBehaviourFeed.h"

#include "GameTime.h"
#include "Player.h"
#include "Unit.h"

#include "playerbot/PlayerbotAI.h"
#include "PlayerbotAIStorage.h"

#include "host/TbUnitHelpers.h"
#include "host/run/TbRunDeathCause.h"

namespace tbhost
{
namespace botai
{

void NoteDamager(Unit* victim, Unit* attacker)
{
    if (!victim || !victim->IsPlayer())
        return;
    if (PlayerbotAI* ai = GET_PLAYERBOT_AI(victim->ToPlayer()))
        ai->NoteDamager(attacker);
}

void NoteKiller(Unit* victim, Unit* killer)
{
    if (!victim || !victim->IsPlayer())
        return;
    PlayerbotAI* ai = GET_PLAYERBOT_AI(victim->ToPlayer());
    if (ai)
        ai->SetLastKiller(killer);
    // #809: the run's death event names the killer. The unit that dealt the blow is read here, while the core still has it; the
    // bot's own record is the fallback when the core named no unit (its guid is then unknown), and it can be the environment.
    // The hook runs on map threads, so the table is entered through its lock (host/run/TbRunDeathCause.h).
    TortoiseBots::run::DeathCause cause;
    cause.atMs = GameTime::GetGameTimeMS();
    if (killer && killer != victim)
    {
        cause.killerKnown = true;
        cause.killerIsPlayer = killer->IsPlayer();
        cause.killerName = killer->GetName();
        cause.killerEntry = killer->IsCreature() ? killer->GetEntry() : 0;
        cause.killerGuid = GuidTextCompat(killer->GetGUID());
    }
    else if (ai)
    {
        auto const& last = ai->GetLastKiller();
        cause.environment = last.isEnvironment;
        cause.killerKnown = !last.isEnvironment && !last.name.empty();
        cause.killerName = last.name;
        cause.killerEntry = last.entry;
        cause.killerIsPlayer = cause.killerKnown && last.entry == 0;
    }
    TortoiseBots::run::deathcause::Record(GuidKeyCompat(victim->GetGUID()), std::move(cause));
}

} // namespace botai
} // namespace tbhost
