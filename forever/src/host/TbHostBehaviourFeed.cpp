// The bot AI's death bookkeeping on ForeverCore: see host/TbHostBehaviourFeed.h. Built only with TORTOISEBOTS_SLICE1
// (CMakeLists.txt): the AI that owns the two fields does not exist in the option-OFF build.
#include "host/TbHostBehaviourFeed.h"

#include "GameTime.h"
#include "Group.h"
#include "Map.h"
#include "Player.h"
#include "Timer.h"
#include "Unit.h"
#include "WorldSession.h"

#include "playerbot/GroupMembers.h"
#include "playerbot/LedgeHoldGlue.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/policy/combat/StaleCombatHitLog.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "PlayerbotAIStorage.h"

#include "host/TbGuidKey.h"
#include "host/TbLiveKeys.h"
#include "host/TbUnitHelpers.h"
#include "host/run/TbRunDeathCause.h"
#include "host/run/TbRunFactsPure.h"
#include "host/run/TbRunHurtLog.h"
#include "runtime/DungeonRunPolicy.h"
#include "runtime/WorldThreadQueue.h"

#include <algorithm>

namespace tbhost
{
namespace botai
{

void FilterPlayerLedCharmDamage(Unit* attacker, Unit* victim, std::uint32_t& damage)
{
    if (!damage || !attacker || !victim || attacker == victim || (!victim->IsPlayer() && !victim->IsPet()))
        return;
    Player* const bot = attacker->IsPlayer() ? attacker->ToPlayer() : attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (bot && bot->GetSession() && bot->GetSession()->IsBot() && ai::AttackersValue::PlayerLedCharmedAlly(victim, bot))
        damage = 0;
}

static TortoiseBots::WorldThreadQueue<std::tuple<ObjectGuid, ObjectGuid, ObjectGuid>> dungeonPlayerAttacks{64};

void NoteDungeonPlayerAttack(Unit* attacker, Unit* target)
{
    Player* const player = attacker ? attacker->ToPlayer() : nullptr;
    Map* const map = player ? player->FindMap() : nullptr;
    if (!map || !map->IsNonRaidDungeon() || !player->GetGroup() || !player->GetSession() || player->GetSession()->IsBot() ||
        (target && (!target->IsAlive() || !player->IsValidAttackTarget(target))))
        return;
    Unit* const swing = player->GetVictim();
    dungeonPlayerAttacks.Enqueue(GuidKeyCompat(player->GetGUID()),
        {player->GetGUID(), target ? target->GetGUID() : ObjectGuid{}, swing ? swing->GetGUID() : ObjectGuid{}});
}

void ApplyDungeonPlayerAttacks()
{
    dungeonPlayerAttacks.Drain([](std::uint64_t, auto const& attack) {
        auto const& [leader, target, swing] = attack;
        Player* const player = GetPlayerCompat(leader);
        if (Group* const group = player ? player->GetGroup() : nullptr;
            group && !group->isRaidGroup() && group->IsLeader(leader))
            for (Player* member : LiveGroupMembers(group))
                if (member != player && member->IsInWorld() && member->FindMap() == player->FindMap())
                    if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(member))
                        botAI->lastPlayerAttack = {leader, target, swing};
    });
}

void NoteDungeonPullHit(Unit* attacker, Unit* victim, bool ability)
{
    Player* const player = attacker ? attacker->ToPlayer() : nullptr;
    Map* const map = player ? player->FindMap() : nullptr;
    if (!map || !map->IsNonRaidDungeon() || !victim || !victim->IsCreature() || !player->GetSession())
        return;

    if (player->GetSession()->IsBot())
    {
        if (ability)
            if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(player))
                botAI->NotePlayerPullHit(victim);
        return;
    }

    Group* const group = player->GetGroup();
    if (ability || !group || !group->IsLeader(player->GetGUID()))
        return;
    for (Player* member : LiveGroupMembers(group))
        if (member != player && member->FindMap() == map && member->IsInWorld() && !member->IsInCombat())
            if (PlayerbotAI* tankAI = GET_PLAYERBOT_AI(member))
                tankAI->NotePlayerPull(player, victim);
}

void NotePlayerChaseContact(Unit* attacker, Unit* victim, bool damage, bool melee)
{
    if (!livekeys::Get().playerKeepClearOfIdle || !victim || !attacker)
        return;

    bool const incoming = ::ai::PlayerChaseCandidate(attacker);
    auto* member = incoming ? victim->ToPlayer() : damage ? attacker->GetCharmerOrOwnerPlayerOrPlayerItself() : nullptr;
    Unit* const enemy = incoming ? attacker : victim;
    Group* const group = member && ::ai::PlayerChaseCandidate(enemy) ? member->GetGroup() : nullptr;
    Map* const map = member ? member->FindMap() : nullptr;
    if (!group || !map || !map->IsNonRaidDungeon())
        return;
    for (Player* bot : LiveGroupMembers(group))
        if (bot && bot->FindMap() == map)
            if (PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot))
            {
                if (incoming && ::ai::PlayerChaseLeader(botAI, bot))
                    botAI->NotePlayerChaseHit(attacker->GetGUID(), member->GetGUID());
                auto& [startedMs, ended] = botAI->openingFight;
                if (ended || (!melee && (!damage || startedMs)) || !::ai::PlayerChaseLeader(botAI, bot, true))
                    continue;
                if (damage && !startedMs)
                    startedMs = WorldTimer::getMSTime();
                ended = melee && member->IsAlive();
            }
}

void NoteDamager(Unit* victim, Unit* attacker, std::uint32_t damage)
{
    if (damage)
        NotePlayerChaseContact(attacker, victim, true);
    // #1265: the stale-combat rule's "something happened to it": a hit counts for both ends, whatever its amount (a training
    // dummy's script takes it to zero). No lock unless the rule is looking at some creature.
    if (std::uint32_t const hitMs = getMSTime(); ::ai::StaleHits().Watching(hitMs))
        for (Unit* const unit : { attacker, victim })
            if (unit && unit->IsCreature())
                ::ai::StaleHits().Note(unit->GetInstanceId(), TortoiseBots::guid::Key(unit->GetGUID()));
    // The player-tank guide's bots wait for its player's own hit on each creature (no lock while no guide runs).
    if (std::uint32_t const nowMs = GameTime::GetGameTimeMS();
        TortoiseBots::run::hurtlog::PlayersWatched(nowMs) && attacker && victim && victim->IsCreature())
        if (Player* const player = attacker->GetCharmerOrOwnerPlayerOrPlayerItself())
            TortoiseBots::run::hurtlog::NotePlayerHit(GuidKeyCompat(player->GetGUID()), GuidKeyCompat(victim->GetGUID()), nowMs);
    // The run's hurt log (the engaged read counts a unit that hurt the party in the last few seconds as reaching its target, UnitFact::
    // reachesTarget): melee, ranged, spell or instant cast alike, as the core fires this hook after a spell's own. Nothing runs, no lock
    // is taken, unless a dungeon run is watching the victim's instance (HurtNoteWanted).
    {
        std::uint32_t const nowMs = GameTime::GetGameTimeMS();
        if (TortoiseBots::run::hurtlog::Active(nowMs) &&
            TortoiseBots::run::facts::HurtNoteWanted(true, victim && (victim->IsPlayer() || victim->IsPet()), attacker && attacker != victim,
                victim && victim->GetMap() && (victim->GetMap()->IsDungeon() || victim->GetMap()->IsRaid())))
        {
            TortoiseBots::run::facts::PartyDamage hit;
            if (Player* const member = victim->ToPlayer(); member && damage)
            {
                std::uint64_t const health = victim->GetHealth();
                hit.victim = GuidKeyCompat(member->GetGUID());
                hit.amount = static_cast<std::uint32_t>(std::min<std::uint64_t>(damage, health));
                hit.health = health - hit.amount;
                hit.maxHealth = member->GetMaxHealth();
                hit.player = member->GetSession() && !member->GetSession()->IsBot();
            }
            TortoiseBots::run::hurtlog::Note(victim->GetInstanceId(), GuidKeyCompat(attacker->GetGUID()), nowMs, hit);
        }
    }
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

void NoteCharmedAllySpellCast(Player* attacker, Unit* target, std::uint32_t spellId)
{
    ai::AttackersValue::CharmedAllyNoteSpellCast(target, attacker, spellId);
}

void NoteCharmedAllyHitOutcome(Unit* victim, Unit* attacker, std::uint32_t spellId)
{
    ai::AttackersValue::CharmedAllyNoteHitOutcome(victim, attacker, spellId);
}

} // namespace botai
} // namespace tbhost
