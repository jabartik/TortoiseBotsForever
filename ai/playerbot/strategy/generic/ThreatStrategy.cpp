
#include "playerbot/playerbot.h"
#include "ThreatStrategy.h"
#include "playerbot/strategy/actions/FankrissFocusActions.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "playerbot/strategy/values/ThreatValues.h"
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/InstanceBoss.h"
#include "playerbot/strategy/actions/GenericActions.h"
#include "playerbot/strategy/actions/GenericSpellActions.h"
#include "playerbot/strategy/actions/EnemyAreaSpell.h"
#include "playerbot/ThreatCapPolicy.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/BotActionLog.h"
#include "PlayerbotAIStorage.h"
#include "host/TbGuidKey.h"
#include "host/TbAoeKeepLanding.h"
#include "Group.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellMgr.h"
#include "WorldSession.h"
#include "host/TbValueHelpers.h"
#include "../../../../runtime/CommandedGroupQuery.h"
#include "../../../../runtime/RemoteCommanderPolicy.h"

#include <atomic>
#include <cstdio>
#include <iterator>
#include <map>
#include <mutex>
#include <unordered_map>

using namespace ai;

namespace
{
// The white damage the threat multiplier exempts: the melee auto-attack, the wand's Shoot and the hunter's Auto Shot.
// The successor white stop has to see them (AiPlayerbot.DungeonRunThreatSuccessorStrict, ThreatCapPolicy.h).
bool AutoAttackAction(Action* action)
{
    return dynamic_cast<MeleeAction*>(action) || dynamic_cast<CastShootAction*>(action) ||
        action->getName() == "auto shot";
}

bool PartyInterruptPassesThreat(Player* bot, Action* action)
{
    auto const* cast = dynamic_cast<CastSpellAction const*>(action);
    if (!cast)
        return false;
    std::string const& spell = cast->GetSpellName();
    if (spell != "kick" && spell != "pummel" && spell != "shield bash" && spell != "counterspell")
        return false;
    if (!TortoiseBots::aoe::PlayerLedDungeon(bot))
        return false;
    Unit* const target = action->GetTarget();
    return target && target->IsAlive() && bot->IsValidAttackTarget(target) && cast->StopsCastOf(target);
}

constexpr uint32 kThreatWipePollMs = 100;
constexpr uint32 kThreatWipeIdleMs = 30000;
constexpr uint32 kThreatWipeRoleCacheMs = 5000;
constexpr size_t kThreatWipeFightLimit = 512;

enum class WipeRole { Tank, DamageBot, Other };

struct ThreatWipeFight
{
    ObjectGuid group;
    ThreatWipeState state;
    float highestTankThreat = 0.0f;
    uint32 rolesAtMs = 0;
    std::unordered_map<ObjectGuid, WipeRole> roles;
};

std::mutex g_threatWipeMutex;
std::map<std::pair<uint32, ObjectGuid>, ThreatWipeFight> g_threatWipeFights;
std::atomic<std::size_t> g_threatWipeFightCount{0};

bool WipeInstance(Player* bot)
{
    return bot && bot->IsInWorld() && bot->GetGroup() && bot->GetMap()->IsDungeon();
}

bool WipeTank(Player* player, Group const* group)
{
    return player && player->IsAlive() && group->IsMember(player->GetGUID()) && PlayerbotAI::IsTank(player);
}

WipeRole WipeRoleOf(ThreatWipeFight& fight, Player* player)
{
    auto const it = fight.roles.find(player->GetGUID());
    if (it != fight.roles.end())
        return it->second;
    WipeRole role = WipeRole::Other;
    WorldSession const* const session = player->GetSession();
    if (PlayerbotAI::IsTank(player))
        role = WipeRole::Tank;
    else if (session && session->IsBot() && PlayerbotAIStorage::Instance().GetAI(player) && !PlayerbotAI::IsHeal(player))
        role = WipeRole::DamageBot;
    fight.roles.emplace(player->GetGUID(), role);
    return role;
}

bool WipeFightActive(Creature* boss)
{
    return boss && boss->IsInWorld() && boss->IsAlive() && boss->IsInCombat() && !boss->IsInEvadeMode();
}

bool WipeBoss(Creature* boss)
{
    return ai::IsInstanceBoss(boss);
}

bool OtherTankTaunted(Creature* boss, Group const* group, Player* previous)
{
    for (AuraEffect const* aura : boss->GetAuraEffectsByType(SPELL_AURA_MOD_TAUNT))
        if (Unit* caster = aura->GetCaster(); caster && caster != previous && WipeTank(caster->ToPlayer(), group))
            return true;
    return false;
}

ThreatWipeState ObserveThreatWipe(Player* bot, Unit* target)
{
    Creature* boss = target ? target->ToCreature() : nullptr;
    if (!boss || !boss->IsInWorld() || boss->GetMap() != bot->GetMap() || !WipeBoss(boss))
        return {};

    auto const key = std::make_pair(boss->GetInstanceId(), boss->GetGUID());
    uint32 const now = WorldTimer::getMSTime();
    std::lock_guard<std::mutex> lock(g_threatWipeMutex);
    if (!WipeFightActive(boss))
    {
        g_threatWipeFights.erase(key);
        g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
        return {};
    }

    Group* const group = bot->GetGroup();
    auto it = g_threatWipeFights.find(key);
    if (it != g_threatWipeFights.end() && now - it->second.state.last.timeMs > kThreatWipeIdleMs)
    {
        g_threatWipeFights.erase(it);
        g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
        it = g_threatWipeFights.end();
    }
    if (it != g_threatWipeFights.end())
    {
        if (it->second.group != group->GetGUID())
            return {};
        if (now - it->second.state.last.timeMs < kThreatWipePollMs &&
            (!it->second.state.open || now - it->second.state.openedMs < kThreatWipeLimitMs))
            return it->second.state;
    }

    Unit* const victim = boss->GetVictim();
    Player* const victimPlayer = victim ? victim->ToPlayer() : nullptr;
    if (it == g_threatWipeFights.end())
    {
        if (!WipeTank(victimPlayer, group))
            return {};
        if (g_threatWipeFights.size() >= kThreatWipeFightLimit)
        {
            auto const oldest = std::max_element(g_threatWipeFights.begin(), g_threatWipeFights.end(),
                [now](auto const& a, auto const& b) {
                    return now - a.second.state.last.timeMs < now - b.second.state.last.timeMs;
                });
            g_threatWipeFights.erase(oldest);
            g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
        }
        it = g_threatWipeFights.try_emplace(key).first;
        g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
        it->second.group = group->GetGUID();
    }

    ThreatWipeFight& fight = it->second;
    if (now - fight.rolesAtMs >= kThreatWipeRoleCacheMs)
    {
        fight.roles.clear();
        fight.rolesAtMs = now;
    }
    Player* const tank = victimPlayer && victimPlayer->IsAlive() && group->IsMember(victimPlayer->GetGUID()) &&
        WipeRoleOf(fight, victimPlayer) == WipeRole::Tank ? victimPlayer : nullptr;
    ThreatManager const& threat = boss->GetThreatManager();
    ThreatWipeSample const sample{now, tank ? tank->GetGUID().GetCounter() : 0, tank ? threat.GetThreat(tank, true) : 0.0f};
    Player* const previous = !fight.state.open && fight.state.last.tank ?
        ObjectAccessor::GetPlayer(*boss, ObjectGuid::Create<HighGuid::Player>(fight.state.last.tank)) : nullptr;
    bool const previousAlive = previous && previous->IsAlive() && group->IsMember(previous->GetGUID());
    float const remaining = previousAlive ? threat.GetThreat(previous, true) : 0.0f;

    float highestThreat = 0.0f;
    fight.highestTankThreat = 0.0f;
    bool const couldOpen = ThreatWipeDetected(fight.state.last, now, remaining, previousAlive, false);
    if (fight.state.open || couldOpen)
        for (ThreatReference const* ref : threat.GetSortedThreatList())
        {
            Unit* const holder = ref ? ref->GetVictim() : nullptr;
            if (!holder || !holder->IsAlive())
                continue;
            float const amount = ref->GetThreat();
            highestThreat = std::max(highestThreat, amount);
            Player* const player = holder->ToPlayer();
            if (player && group->IsMember(player->GetGUID()) && WipeRoleOf(fight, player) == WipeRole::Tank)
                fight.highestTankThreat = std::max(fight.highestTankThreat, amount);
        }
    UpdateThreatWipe(fight.state, sample, remaining, previousAlive, couldOpen && OtherTankTaunted(boss, group, previous),
        sample.threat > 0.0f && sample.threat >= highestThreat);
    return fight.state;
}

bool TryWipeTaunt(PlayerbotAI* ai, Creature* boss, ThreatWipeState const& state)
{
    Player* const bot = ai->GetBot();
    if (!state.open || state.lostTank != bot->GetGUID().GetCounter() || TargetTauntImmune(boss))
        return false;
    Unit* const victim = boss->GetVictim();
    if (victim == bot || TauntTargetHeldByOtherTank(bot, boss))
        return false;
    char const* spell = nullptr;
    switch (bot->GetClass())
    {
        case CLASS_WARRIOR: spell = "taunt"; break;
        case CLASS_DRUID: spell = "growl"; break;
        case CLASS_PALADIN: spell = "hand of reckoning"; break;
        case CLASS_SHAMAN: spell = "earthshaker slam"; break;
        default: return false;
    }
    SpellCastResult result = SPELL_CAST_OK;
    if (TauntRefusedByGate(ai, bot, boss, spell))
        return false;
    if (ai->CanCastSpell(spell, boss, 0, nullptr, false, false, false, &result) && ai->CastSpell(spell, boss))
        return true;
    return bot->GetClass() == CLASS_PALADIN && victim && bot->GetGroup()->IsMember(victim->GetGUID()) &&
        ai->CanCastSpell("righteous defense", victim, 0, nullptr, false, false, false, &result) &&
        ai->CastSpell("righteous defense", victim);
}

bool WipeDamageAction(Action* action)
{
    if (AutoAttackAction(action))
        return true;
    if (action->GetThreatType() != ActionThreatType::ACTION_THREAT_SINGLE ||
        dynamic_cast<CastHealingSpellAction*>(action) || dynamic_cast<CurePartyMemberAction*>(action) ||
        dynamic_cast<CastInterruptSpellAction*>(action))
        return false;
    if (auto* cast = dynamic_cast<CastSpellAction*>(action))
        if (SpellInfo const* spell = sSpellMgr->GetSpellInfo(cast->GetSpellID(), DIFFICULTY_NONE))
            return !spell->IsPositive() && !spell->HasEffect(SPELL_EFFECT_DISPEL) &&
                !spell->HasEffect(SPELL_EFFECT_INTERRUPT_CAST) && !spell->HasAura(SPELL_AURA_MOD_SILENCE) &&
                !IsEnemyAreaSpell(spell);
    return true;
}

// Whether the bot's own role is healer, for the party-cure exemption. PlayerbotAI::IsHeal falls through to the role
// calculator, which walks the whole group, and a threat multiplier runs every tick for every action: the answer is kept per
// bot for kHealerRoleCacheMs (a role changes by respec or a forced role, never within a second or two).
constexpr uint32 kHealerRoleCacheMs = 5000;

std::mutex g_healerRoleCacheMutex;
std::unordered_map<uint64, std::pair<uint32, bool>> g_healerRoleCache;

bool BotIsHealerCached(Player* bot)
{
    uint32 const nowMs = WorldTimer::getMSTime();
    uint64 const key = TortoiseBots::guid::Key(bot->GetGUID());
    {
        std::lock_guard<std::mutex> lock(g_healerRoleCacheMutex);
        auto const it = g_healerRoleCache.find(key);
        if (it != g_healerRoleCache.end() && nowMs - it->second.first < kHealerRoleCacheMs)
            return it->second.second;
    }
    bool const healer = PlayerbotAI::IsHeal(bot);
    std::lock_guard<std::mutex> lock(g_healerRoleCacheMutex);
    if (g_healerRoleCache.size() > 4096)
        g_healerRoleCache.clear();
    g_healerRoleCache[key] = {nowMs, healer};
    return healer;
}

// The one exemption both threat checks share (the reset window and the ordinary high-threat veto). The role is read
// only for a party cure with the key off: a heal, a non-cure and a cure under DungeonRunCureIgnoresThreat decide
// without it (no roster scan on the common path).
bool ThreatCapCureExempt(Player* bot, bool heal, bool cure)
{
    bool const key = sPlayerbotAIConfig.dungeonRunCureIgnoresThreat;
    return ThreatCapExempt(heal, cure, key, cure && !key && !heal && BotIsHealerCached(bot));
}

// One BossTacticsThreatReset row per bot per reset window: a walk reads whether the hold fired when it should. The key
// packs the reset and which of the three gap windows it is, so one reset can log up to three windows.
std::mutex g_threatResetLogMutex;
std::unordered_map<std::uint64_t, std::uint64_t> g_threatResetLog;

void LogThreatResetHold(PlayerbotAI* ai, Player* bot, std::uint8_t pct, float ref, std::uint32_t sinceMs,
                        std::uint32_t lastResetMs, std::uint32_t windowIndex)
{
    if (!sPlayerbotAIConfig.hasLog("bot_events.csv"))
        return;
    const std::uint64_t windowKey = (static_cast<std::uint64_t>(lastResetMs) << 8) | windowIndex;
    {
        std::lock_guard<std::mutex> lock(g_threatResetLogMutex);
        auto const it = g_threatResetLog.find(TortoiseBots::guid::Key(bot->GetGUID()));
        if (it != g_threatResetLog.end() && it->second == windowKey)
            return;
        g_threatResetLog[TortoiseBots::guid::Key(bot->GetGUID())] = windowKey;
        if (g_threatResetLog.size() > 4096)
            g_threatResetLog.clear();
    }
    char info1[96];
    snprintf(info1, sizeof(info1), "reset hold: pct=%u ref=%.0f since_ms=%u", static_cast<unsigned>(pct), ref,
             sinceMs);
    sPlayerbotAIConfig.logEvent(ai, "BossTacticsThreatReset", info1, "");
}

// One row per bot and second while an interrupt is vetoed with AiPlayerbot.InterruptIgnoresThreat on: the bot's
// threat, the tank's, the interrupt's flat threat and the pull line it was measured against, so a live run shows why
// a Kick or Counterspell still waited (the engine's own `MULT threat x0.000` line carries no numbers).
constexpr uint32 kInterruptVetoLogGapMs = 1000;

std::mutex g_interruptVetoLogMutex;
std::unordered_map<uint64, uint32> g_interruptVetoLog;

void LogInterruptVeto(PlayerbotAI* ai, Player* bot, CastInterruptSpellAction const* action, float botThreat,
                      float tankThreat, float flatThreat, bool ranged)
{
    uint32 const nowMs = WorldTimer::getMSTime();
    {
        std::lock_guard<std::mutex> lock(g_interruptVetoLogMutex);
        uint32& last = g_interruptVetoLog[TortoiseBots::guid::Key(bot->GetGUID())];
        if (last != 0 && nowMs - last < kInterruptVetoLogGapMs)
            return;
        last = nowMs;
        if (g_interruptVetoLog.size() > 4096)
        {
            for (auto it = g_interruptVetoLog.begin(); it != g_interruptVetoLog.end();)
                it = nowMs - it->second > kInterruptVetoLogGapMs * 600 ? g_interruptVetoLog.erase(it) : std::next(it);
        }
    }
    char info[192];
    snprintf(info, sizeof(info), "ThreatCap interrupt spell=%s pct=%.0f flat=%.0f line=%.2f bot=%.0f tank=%.0f",
             action->GetSpellName().c_str(), ThreatCapPercentOf(botThreat + flatThreat, tankThreat), flatThreat,
             AggroPullFactor(ranged), botThreat, tankThreat);
    ai::botdiag::BotActionLog::Write(ai, "THREAT", "%s", info);
    if (sPlayerbotAIConfig.hasLog("bot_events.csv"))
        sPlayerbotAIConfig.logEvent(ai, "ThreatCapInterrupt", info, "");
}
}

void ai::UpdateThreatWipeHold(PlayerbotAI* ai)
{
    if (!sPlayerbotAIConfig.threatWipeHold)
        return;
    Player* const bot = ai->GetBot();
    if (!WipeInstance(bot))
        return;

    if (bot->IsInCombat())
        ForEachThreatenerCompat(bot, [bot](Unit* target) {
            ObserveThreatWipe(bot, target);
            return false;
        });

    std::vector<ObjectGuid> bosses;
    {
        auto const instance = bot->GetInstanceId();
        std::lock_guard<std::mutex> lock(g_threatWipeMutex);
        auto const first = g_threatWipeFights.lower_bound({instance, ObjectGuid::Empty});
        for (auto it = first; it != g_threatWipeFights.end() && it->first.first == instance; ++it)
            if (it->second.group == bot->GetGroup()->GetGUID())
                bosses.push_back(it->first.second);
    }
    bool taunted = false;
    for (ObjectGuid const& guid : bosses)
    {
        Creature* const boss = bot->GetMap()->GetCreature(guid);
        if (!boss)
        {
            std::lock_guard<std::mutex> lock(g_threatWipeMutex);
            g_threatWipeFights.erase({bot->GetInstanceId(), guid});
            g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
            continue;
        }
        ThreatWipeState const state = ObserveThreatWipe(bot, boss);
        if (bot->IsAlive() && !taunted)
            taunted = TryWipeTaunt(ai, boss, state);
    }

    if (Unit* victim = bot->GetVictim();
        victim && bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING) && ThreatWipeHolds(bot, victim))
        bot->AttackStop();
    if (Spell* shot = bot->GetCurrentSpell(CURRENT_AUTOREPEAT_SPELL))
        if (ThreatWipeHolds(bot, ai->GetUnit(shot->m_targets.GetUnitTargetGUID())))
            bot->InterruptSpell(CURRENT_AUTOREPEAT_SPELL);
}

bool ai::ThreatWipeHolds(Player* bot, Unit* target)
{
    if (!sPlayerbotAIConfig.threatWipeHold)
        return false;
    if (g_threatWipeFightCount.load(std::memory_order_relaxed) == 0)
        return false;
    WorldSession const* const session = bot ? bot->GetSession() : nullptr;
    if (!session || !session->IsBot() || !WipeInstance(bot))
        return false;
    Creature* const boss = target ? target->ToCreature() : nullptr;
    if (!WipeFightActive(boss) || boss->GetMap() != bot->GetMap())
        return false;

    bool damageBot;
    float highestTankThreat;
    {
        // The damage hook can run on a map thread, where looking up roles can walk players on other maps.
        std::lock_guard<std::mutex> lock(g_threatWipeMutex);
        auto const it = g_threatWipeFights.find({bot->GetInstanceId(), target->GetGUID()});
        if (it == g_threatWipeFights.end() || it->second.group != bot->GetGroup()->GetGUID())
            return false;
        ThreatWipeFight const& fight = it->second;
        if (!fight.state.open || WorldTimer::getMSTime() - fight.state.openedMs >= kThreatWipeLimitMs)
            return false;
        auto const role = fight.roles.find(bot->GetGUID());
        damageBot = role != fight.roles.end() && role->second == WipeRole::DamageBot;
        highestTankThreat = fight.highestTankThreat;
    }
    return WipeBoss(boss) && damageBot &&
        ThreatWipeDamageHeld(true, boss->GetThreatManager().GetThreat(bot, true), highestTankThreat);
}

bool ai::ThreatWipeReservesTaunt(Player* bot, Unit* target, uint32 spellId)
{
    if (!sPlayerbotAIConfig.threatWipeHold || !target || target->GetVictim() != bot)
        return false;
    SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!spell || !(spell->HasAura(SPELL_AURA_MOD_TAUNT) || spell->HasEffect(SPELL_EFFECT_ATTACK_ME)) ||
        !WipeInstance(bot) || !WipeFightActive(target->ToCreature()))
        return false;
    std::lock_guard<std::mutex> lock(g_threatWipeMutex);
    auto const it = g_threatWipeFights.find({bot->GetInstanceId(), target->GetGUID()});
    return it != g_threatWipeFights.end() && it->second.group == bot->GetGroup()->GetGUID() &&
        it->second.state.lostTank == bot->GetGUID().GetCounter();
}

void ai::FilterThreatWipeDamage(Unit* attacker, Unit* victim, uint32& damage)
{
    if (!sPlayerbotAIConfig.threatWipeHold || !attacker || !victim || !damage || !victim->IsCreature())
        return;
    Player* const owner = attacker->GetCharmerOrOwnerPlayerOrPlayerItself();
    if (ThreatWipeHolds(owner, victim))
        damage = 0;
}

void ai::ClearThreatWipeFight(Unit* target)
{
    if (!sPlayerbotAIConfig.threatWipeHold || !target || !target->IsCreature())
        return;
    std::lock_guard<std::mutex> lock(g_threatWipeMutex);
    g_threatWipeFights.erase({target->GetInstanceId(), target->GetGUID()});
    g_threatWipeFightCount.store(g_threatWipeFights.size(), std::memory_order_relaxed);
}

bool ai::ThreatResetHolds(PlayerbotAI* ai, Player* bot, Unit* target)
{
    if (!sPlayerbotAIConfig.dungeonRunThreatResetWindow)
        return false;
    if (!target || target->IsPlayer() || !bot->GetGroup())
        return false;
    if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
        return false;
    // The row is read before the fight's seek snapshot: the snapshot costs a lock.
    const ThreatResetWindow* const win = GetBossTactics().ThreatResetWindowOf(target->GetMapId(), target->GetEntry());
    if (!win)
    {
        ai->ThreatResetCap().Update(false, false, 0.0f, 0.0f, 0);
        return false;
    }
    SeekCycleView view;
    if (!SeekCycleSnapshot(bot->GetInstanceId(), TortoiseBots::guid::Key(target->GetGUID()), view) || !view.valid)
    {
        ai->ThreatResetCap().Update(false, false, 0.0f, 0.0f, 0);
        return false;
    }
    const std::uint32_t nowMs = WorldTimer::getMSTime();
    const std::uint32_t sinceMs = ThreatResetSince(nowMs, view.lastResetMs, view.engageMs);
    const std::uint32_t windowIndex = ThreatResetWindowIndex(sinceMs, win->minGapMs, win->maxGapMs);
    // A shut window holds nothing: drop the latch before the tank list is built, so the common read costs no scan.
    if (windowIndex == 0)
    {
        ai->ThreatResetCap().Update(false, false, 0.0f, 0.0f, 0);
        return false;
    }
    const float botThreat = sServerFacade.GetThreatManager(target).GetThreat(bot);
    const float ref = ThreatValue::GetResetSuccessorThreat(ai, target);
    const bool held = ai->ThreatResetCap().Update(true, true, botThreat, ref, win->stopPct);
    if (held)
        LogThreatResetHold(ai, bot, ThreatPctSaturated(botThreat, ref), ref, sinceMs, view.lastResetMs, windowIndex);
    return held;
}
float ThreatMultiplier::GetValue(Action* action)
{
    if (sPlayerbotAIConfig.threatWipeHold && action && WipeInstance(bot) &&
        WipeDamageAction(action) && ThreatWipeHolds(bot, action->GetTarget()))
        return 0.0f;

    // Per-fight suppression (mod-playerbots "neglect threat"): a boss
    // fight strategy that owns positioning/targeting sets this while
    // engaged so threat gating does not veto its scripted target choice.
    if (AI_VALUE(bool, "neglect threat"))
        return 1.0f;

    if (action == NULL)
        return 1.0f;

    // AiPlayerbot.DungeonRunThreatResetWindow: around each expected Cause Insanity, a damage dealer at or above the
    // row's stop percent of the best tank that does not hold Hakkar stops every damage action on him, white damage
    // included, so the reset hands him to a tank. Heals and cures are never held, and an action aimed at another
    // target keeps its damage.
    if (sPlayerbotAIConfig.dungeonRunThreatResetWindow)
    {
        Unit* const resetTarget = AI_VALUE(Unit*, "current target");
        bool const resetCure = dynamic_cast<CurePartyMemberAction*>(action) != nullptr;
        if (!ThreatCapCureExempt(bot, dynamic_cast<CastHealingSpellAction*>(action) != nullptr, resetCure) &&
            (AutoAttackAction(action) || action->GetThreatType() != ActionThreatType::ACTION_THREAT_NONE) &&
            (!action->GetTarget() || action->GetTarget() == resetTarget) &&
            ThreatResetHolds(ai, bot, resetTarget))
            return 0.0f;
    }

    // AiPlayerbot.DungeonRunThreatSuccessorStrict: on a boss whose `threat_successor` row carries `strict` (a plain
    // successor row clears the latch and keeps the old exemption) the auto-attack, the wand's Shoot and
    // Auto Shot do not start again while this bot's white stop holds (92 % stop, 85 % resume; tanks never; a 0 reference
    // never stops them). The row decides before the percentage is read; a target without it clears the latch. Auto Shot
    // is SINGLE-threat, so the 80 % veto below still gates its restart. Key off: the old exemption below.
    if (sPlayerbotAIConfig.dungeonRunThreatSuccessorStrict && AutoAttackAction(action))
    {
        Unit* const target = AI_VALUE(Unit*, "current target");
        if (!StrictSuccessorTarget(sPlayerbotAIConfig.dungeonRunThreatSuccessorStrict, StrictThreatSuccessorRow(target)))
            ai->SuccessorWhiteCap().Update(false, false, 0);
        else if (ai->SuccessorWhiteCap().Update(true, PlayerbotAI::IsTank(bot),
                     AI_VALUE2(uint8, "threat", "current target"),
                     AI_VALUE2(float, "tank threat", "current target") == 0.0f))
            return 0.0f;
    }

    if (action->GetThreatType() == ActionThreatType::ACTION_THREAT_NONE)
        return 1.0f;

    // Burn the raid's timed Fankriss Spawn before its enrage. Single-target
    // only; boss damage and unrelated AoE keep their threat gates.
    if (action->GetThreatType() == ActionThreatType::ACTION_THREAT_SINGLE &&
        FankrissBurnSpawn(ai, action->GetTarget()))
        return 1.0f;

    // Heals never back off. CastHealingSpellAction carries the AoE threat
    // type, and the threat value reads 100 for any mob in combat that the
    // tank has not touched yet, so while the tank was mounted, idle or on
    // another mob the veto held every heal and shield and the healer
    // watched the party die at full mana. The back-off is for damage that
    // pulls a mob off the tank; a heal that keeps the mob's victim alive is
    // never the worse choice. mod-playerbots does not give its healers this
    // multiplier by default, and its FocusMultiplier exempts heals the same
    // way.
    // A party cure or dispel joins the heals behind AiPlayerbot.DungeonRunCureIgnoresThreat: it is a SINGLE-threat
    // CastSpellAction, so a healer whose own threat on its target sat at the high line had every cure vetoed and
    // Jin'do's Hex stayed on the tank for its full 5 s (ThreatCapPolicy.h ThreatCapExempt).
    // A healer's own party cure is exempt with the key off too (TBF #1002: a holy priest never cast Dispel Magic on a
    // party member).
    // An interrupt joins the heals behind AiPlayerbot.InterruptIgnoresThreat: Kick and the other pure interrupts are
    // SINGLE-threat spell actions, so a rogue at the high line had every Kick vetoed and stood idle at full energy
    // while the caster finished. It is measured on the interrupt's own target (the "interrupt target" pick, which can
    // be another mob than the current target) against the core's pull line: the bot's threat plus the interrupt's flat
    // threat (spell threat table) under 110 % of the tank's when the mob can reach the bot in melee, 130 % otherwise
    // (ThreatCapPolicy.h ThreatCapInterruptExempt). Earth Shock and Death Coil rows stay gated.
    bool const heal = dynamic_cast<CastHealingSpellAction*>(action) != nullptr;
    bool const cure = dynamic_cast<CurePartyMemberAction*>(action) != nullptr;
    if (PartyInterruptPassesThreat(bot, action))
        return 1.0f;
    CastInterruptSpellAction const* interruptAction = dynamic_cast<CastInterruptSpellAction*>(action);
    bool const interrupt = interruptAction != nullptr && interruptAction->IgnoresThreatCap();
    bool const interruptKey = interrupt && sPlayerbotAIConfig.interruptIgnoresThreat;
    float interruptBotThreat = 0.0f;
    float interruptTankThreat = 0.0f;
    float interruptFlatThreat = 0.0f;
    bool interruptRanged = false;
    if (interruptKey)
    {
        Unit* const interruptTarget = action->GetTarget();
        interruptBotThreat = ThreatValue::GetThreat(bot, interruptTarget);
        interruptTankThreat = ThreatValue::GetTankThreat(ai, interruptTarget);
        if (SpellThreatEntry const* threatEntry = sSpellMgr->GetSpellThreatEntry(interruptAction->GetSpellID()))
            interruptFlatThreat = static_cast<float>(threatEntry->flatMod);
        // The core's own test for the 110 % rule: can the mob reach this attacker with a melee swing.
        interruptRanged = !interruptTarget || !interruptTarget->IsWithinMeleeRange(bot);
    }
    if (ThreatCapCureExempt(bot, heal, cure) ||
        ThreatCapInterruptExempt(interrupt, sPlayerbotAIConfig.interruptIgnoresThreat, interruptBotThreat,
                                 interruptTankThreat, interruptFlatThreat, interruptRanged))
        return 1.0f;

    if (!AI_VALUE(bool, "group"))
        return 1.0f;

    if (action->GetThreatType() == ActionThreatType::ACTION_THREAT_AOE)
    {
        auto const* cast = dynamic_cast<CastSpellAction const*>(action);
        if (cast && cast->HasTankAreaPoint())
            return cast->TankAreaThreat() >= 50 ? 0.0f : 1.0f;
        uint8 threat = AI_VALUE2(uint8, "threat", "aoe");
        if (threat >= 50)
            return 0.0f;
    }


    if (ai->HasStrategy("debug threat", BotState::BOT_STATE_COMBAT))
    {
        if (ai->GetMaster())
        {
            if (AI_VALUE2(bool, "trigger active", "high threat"))
            {
                ai->GetBot()->SendPlaySpellVisualKit(6372, 0, 0);
            }
            else if (AI_VALUE2(bool, "trigger active", "medium threat"))
            {
                ai->GetBot()->SendPlaySpellVisualKit(5036, 0, 0);
            }
        }
    }

    if (AI_VALUE2(bool, "trigger active", "high threat"))
    {
        // In a commanded party a mob already hitting the healer or a damage
        // bot is off the tank: backing off it leaves it there
        // (RemoteCommander::CommandedBackoffYields). On a taunt-immune target
        // the back-off is never yielded: the tank cannot take it back, so the
        // damage has to stop for the tanks' threat to pass the member.
        Unit* target = AI_VALUE(Unit*, "current target");
        Unit* victim = target ? target->GetVictim() : nullptr;
        Player* victimPlayer = victim ? victim->ToPlayer() : nullptr;
        bool const hitsMember = victimPlayer && bot->GetGroup() && bot->GetGroup()->IsMember(victimPlayer->GetGUID());
        if (hitsMember && TortoiseBots::RemoteCommander::CommandedBackoffYields(
                TortoiseBots::BotCommands::IsInCommandedGroup(bot), true, PlayerbotAI::IsTank(victimPlayer),
                TargetTauntImmune(target)))
            return 1.0f;
        if (interruptKey)
            LogInterruptVeto(ai, bot, interruptAction, interruptBotThreat, interruptTankThreat, interruptFlatThreat,
                             interruptRanged);
        return 0.0f;
    }

    return 1.0f;
}

// The successor white stop (AiPlayerbot.DungeonRunThreatSuccessorStrict): the trigger stops the swing and the auto-repeat
// itself in the trigger pass and is never active, so its handler is never queued. The handler is a no-op at
// ACTION_PASSTROUGH only so the node's first relevance is 100: Engine::ProcessTriggers(minimal) checks just the nodes at
// 100 or more, and an empty node (-1) was skipped on every minimal tick, letting a swing run on past the line. Key off:
// the trigger returns at its first line.
void ThreatStrategy::InitCombatTriggers(std::list<TriggerNode*> &triggers)
{
    triggers.push_back(new TriggerNode("successor white cap",
        NextAction::array(0, new NextAction("successor white cap noop", ACTION_PASSTROUGH), NULL)));
    // AiPlayerbot.DungeonRunThreatResetWindow's white-damage stop: the trigger stops the swing and auto-repeat in the
    // trigger pass and is never active, so its handler is never queued (the same shape as the successor stop).
    triggers.push_back(new TriggerNode("threat reset white stop",
        NextAction::array(0, new NextAction("threat reset white stop noop", ACTION_PASSTROUGH), NULL)));
}

void ThreatStrategy::InitCombatMultipliers(std::list<Multiplier*> &multipliers)
{
    multipliers.push_back(new ThreatMultiplier(ai));
}
