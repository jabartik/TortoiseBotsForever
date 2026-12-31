#include <cmath>
#include <map>
#include <mutex>
#include <vector>

#include "playerbot/playerbot.h"
#include "DpsTargetValue.h"
#include "TankTargetValue.h"   // FollowReachEnemy
#include "FankrissSpawnTarget.h"
#include "../actions/FankrissFocusActions.h"
#include "playerbot/strategy/actions/ViscidusActions.h"
#include "playerbot/strategy/actions/MovementActions.h"
#include "LeastHpTargetValue.h"
#include "AttackersValue.h"
#include "PossibleAttackTargetsValue.h"
#include "playerbot/policy/combat/DpsTargetPolicy.h"
#include "playerbot/FourHorsemenRotationPolicy.h"
#include "playerbot/GroupMembers.h"
#include "playerbot/policy/combat/RunnerFinishPolicy.h"
#include "playerbot/policy/combat/RunnerGuardPolicy.h"
#include "playerbot/FightTetherGlue.h"
#include "playerbot/policy/combat/PackSafeKillPolicy.h"
#include "playerbot/policy/combat/MeleeTankFallbackPolicy.h"
#include "playerbot/policy/combat/StandPullLeashPolicy.h"
#include "playerbot/strategy/actions/ReachTargetActions.h"
#include "Map.h"
#include "PhasingHandler.h"
#include "playerbot/policy/combat/RangedApproachPolicy.h"
#include "playerbot/BossTacticsMgr.h"
#include "playerbot/strategy/actions/BossTacticsActions.h"
#include "host/TbGuidKey.h"
#include "host/TbIgnore.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunPlan.h"
#include "playerbot/BossPlanTarget.h"
#include "runtime/BossPlanQuery.h"
#include "runtime/DungeonRunTuning.h"
#include "TargetChangeNote.h"

using namespace ai;

namespace
{
    // Four Horsemen mark rotation (FourHorsemenRotateAction): while the
    // bot's stored corner choice holds, its dps target is the horseman at
    // that corner. Without this "dps assist" resets the target to the tank's
    // horseman and the bot walks back into the mark it just left. A stay
    // order parks the bot, so the override stands down with it.
    Unit* FourHorsemenRotationTarget(PlayerbotAI* ai, Player* bot)
    {
        if (bot->GetMapId() != 533)
            return nullptr;
        AiObjectContext* context = ai->GetAiObjectContext();
        const int fromIdx = context->GetValue<int32>("manual int", kFourHorsemenFromKey)->Get() - 1;
        const int toIdx = context->GetValue<int32>("manual int", kFourHorsemenToKey)->Get() - 1;
        auto getStacks = [&](uint32 markSpell) -> uint32
        {
            Aura* aura = ai->GetAura(markSpell, bot);
            return aura ? aura->GetStackAmount() : 0;
        };
        auto findHorseman = [&](int idx) -> Unit*
        {
            for (ObjectGuid const& guid : context->GetValue<std::list<ObjectGuid>>("attackers")->Get())
            {
                Unit* unit = ai->GetUnit(guid);
                if (unit && unit->IsAlive() && unit->GetEntry() == kFourHorsemenEntries[idx])
                    return unit;
            }
            return nullptr;
        };
        return FourHorsemenRotationTargetRaw<Unit>(fromIdx, toIdx, getStacks, findHorseman,
            ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT));
    }

    // Wasted DPS targets (mod-playerbots RaidMcStrategy::AppendTargetExclusions,
    // plus the vanilla Razuvious Understudies): Majordomo cannot die, Core
    // Ragers heal to full while Golemagg lives, and Understudies are the
    // priests' Mind Control tanks while Razuvious lives. Tanks still pick
    // them up through their own target selection.
    bool IsWastedDpsTarget(PlayerbotAI* ai, Unit* unit)
    {
        uint32 const entry = unit->GetEntry();
        uint32 boss = 0;
        if (entry == 12018)
            return true;
        if (entry == 11672)
            boss = 11988;
        else if (entry == 16803)
            boss = 16061;
        else
            return false;
        for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
        {
            Unit* other = ai->GetUnit(guid);
            if (other && other->IsAlive() && other->GetEntry() == boss)
                return true;
        }
        return false;
    }


    // Whether a guid key names a unit of this bot's own fight (its attackers list): that unit is this fight's, not an
    // unpulled pack's.
    bool InThisFight(PlayerbotAI* ai, std::uint64_t guidKey)
    {
        for (ObjectGuid const& g : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
            if (TortoiseBots::guid::Key(g) == guidKey)
                return true;
        return false;
    }

    // The sight reads left to this bot's pick (ai::kPackSafeSightBudget, set at the start of DpsTargetValue::Calculate;
    // a bot's value runs on one map thread at a time).
    thread_local int g_packSafeBudget = 0;

    // Each bot's memory of the mobs it was asked about (ai::PackSafeBook): the 2 s verdict and the 8 s refusal clock.
    std::mutex g_packSafeMutex;
    std::map<std::uint64_t, ai::PackSafeBook> g_packSafeBooks;

    // Whether a party member is hurt enough that the guard stands down: no living tank in the group, or a living member
    // below half health.
    void PartyNeedsHelp(Group* group, Player* bot, bool& tankLive, bool& anyLow)
    {
        tankLive = false;
        anyLow = false;
        for (Player* member : LiveGroupMembers(group))
        {
            if (!member->IsAlive() || member->GetMapId() != bot->GetMapId())
                continue;
            tankLive = tankLive || PlayerbotAI::IsTank(member);
            anyLow = anyLow || member->GetHealthPct() < 50.0f;
        }
    }

    // #954: whether a melee DPS bot leaves `target` alone because the walk to it would wake an unpulled pack
    // (PackSafeKillPolicy.h): it takes another mob, or waits by the tank. Only a melee DPS bot of a group in a
    // (non-raid) dungeon; a tank, a healer and a ranged bot do not run to the mob, and nothing else is bounded by it.
    // A mob within a few yards and in sight is fought where the bot stands. The packs are the run's own pack read
    // (60 yd round the mob, cached) minus the units that already fight, have a victim, are passive or cannot be
    // attacked, and the units of this bot's fight, so a read that fails or finds nothing changes nothing. Never
    // refused: a raid-marked target (the skull included; the owner's marks are orders, as explicit orders are), a mob
    // that hits a party member who is no tank while no tank lives or a member is below half health, and a mob already
    // refused for 8 s. The verdict is kept 2 s per bot and mob and the sight reads are capped per pass, so the guard
    // costs a few reads a second. The walk is the straight line, so stairs and ramps can read as blocked (it fails
    // open). A player's order is not filtered here.
    bool KillWakesPack(PlayerbotAI* ai, Player* bot, Unit* target)
    {
        if (!ai || !bot || !target || !bot->GetGroup() || PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot) ||
            ai->IsRanged(bot))
            return false;
        if (PlayerChaseCandidate(target) && PlayerChaseLeader(ai, bot))
            return false;
        Map* const map = bot->FindMap();
        if (!map || !map->IsDungeon() || map->IsRaid())
            return false;
        Group* const group = bot->GetGroup();
        for (int icon = 0; icon < 8; ++icon)
            if (group->GetTargetIcon(icon) == target->GetGUID())
                return false;
        if (Unit* victim = target->GetVictim())
        {
            // A member's pet or charm being hit counts as the member being hit.
            Player* const hit = victim->GetCharmerOrOwnerPlayerOrPlayerItself();
            if (hit && hit->GetGroup() == group && !PlayerbotAI::IsTank(hit))
            {
                bool tankLive = false, anyLow = false;
                PartyNeedsHelp(group, bot, tankLive, anyLow);
                if (!ai::PackSafeMayRefuse(true, tankLive, anyLow))
                    return false;
            }
        }
        // A mob within a few yards and in sight needs no walk and no read (across a wall it does need the way round).
        if (!ai::KillWalkNeedsPackRead(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                target->GetPositionX(), target->GetPositionY(), target->GetPositionZ()) &&
            bot->IsWithinLOSInMap(target))
            return false;

        std::uint32_t const now = WorldTimer::getMSTime();
        std::uint64_t const botKey = TortoiseBots::guid::Key(bot->GetGUID());
        std::uint64_t const targetKey = TortoiseBots::guid::Key(target->GetGUID());
        ai::PackSafeEntry entry;
        {
            std::lock_guard<std::mutex> lock(g_packSafeMutex);
            entry = g_packSafeBooks[botKey].Touch(targetKey, now);
        }
        bool wakes = entry.wakes;
        if (!ai::PackSafeVerdictFresh(entry, now))
        {
            wakes = false;
            std::vector<ai::RunnerPackReach> packs;
            if (TortoiseBots::run::RunnerPacksOfMember(bot, target, packs, false) && !packs.empty())
            {
                auto const pulled = [ai](std::uint64_t guid) { return InThisFight(ai, guid); };
                // A pack with no sight of the walk (a wall between) does not aggro.
                auto const sees = [map](ai::RunnerPackReach const& pack, float x, float y, float z)
                {
                    return map->isInLineOfSight(PhasingHandler::GetEmptyPhaseShift(), pack.x, pack.y, pack.z + 2.0f, x,
                        y, z + 2.0f, LINEOFSIGHT_ALL_CHECKS, VMAP::ModelIgnoreFlags::Nothing);
                };
                wakes = ai::KillWalkWakesPack(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(),
                    target->GetPositionX(), target->GetPositionY(), target->GetPositionZ(), targetKey, packs, pulled,
                    sees, g_packSafeBudget);
            }
            // A pass that ran past its budget read nothing worth keeping: it asks again next time.
            if (g_packSafeBudget >= 0)
                ai::PackSafeStoreVerdict(entry, now, wakes);
        }
        bool const refuse = ai::PackSafeRefuse(entry, now, wakes);
        entry.touchMs = now;
        {
            std::lock_guard<std::mutex> lock(g_packSafeMutex);
            ai::PackSafePruneBooks(g_packSafeBooks, now);
            ai::PackSafeBook& book = g_packSafeBooks[botKey];
            book.Touch(targetKey, now) = entry;
        }
        return refuse;
    }

    // Whether an explicit attack order on `unit` is a one_at_a_time non-pick: the unit's entry has a one_at_a_time row
    // and the unit is not the sole pick of the fight. The ordered bot must then fall through to the normal pick, which
    // sends it to the sole pick (HeldDpsTarget drops the non-pick), so a focus order cannot leave a bot on a Servant
    // the whole fight is not killing. Only this case: every other explicit order is returned unchanged, tanks and
    // healers included.
    bool OrderedOneAtATimeNonPick(PlayerbotAI* ai, Player* bot, Unit* unit)
    {
        if (!ai || !bot || !unit)
            return false;
        if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
            return false;
        const BossTacticTable& table = GetBossTactics();
        const std::vector<BossTacticRow>* rows = table.Rows(bot->GetMapId(), unit->GetEntry());
        if (!rows)
            return false;
        bool pacedRow = false;
        for (const BossTacticRow& row : *rows)
            pacedRow = pacedRow || row.kind == BossTacticKind::OneAtATime;
        // Opt-in like HeldDpsTarget: only a bot that runs "boss tactics" in combat is paced, so a bot without it keeps
        // its explicit order.
        if (!pacedRow || !ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT))
            return false;
        return OneAtATimeHolds(SoleKillGuid(ai, unit->GetEntry()), TortoiseBots::guid::Key(unit->GetGUID()));
    }

    // Whether a free DPS bot leaves `unit` alone: a hold_kill row of its own entry holds it while the row's blocker lives
    // (KillHeld), a gate_hold row spares it at its health gate while its blocker fights (GateHeld), and a one_at_a_time
    // row of its entry holds every unit that is not the pick. Opt-in like the tank pickup (IsTankHoldPickup): only a bot
    // that runs "boss tactics" in combat holds.
    // Cheapest check first: the candidate's rows (a map without such rows, which is every map but ZG, returns on the
    // first lookup), then the strategy, then the role gate the hold-kill action uses (IsFreeDps: a tank or a healer keeps
    // its own pick, an explicit attack order wins). The blocker counts are the "hold kill blockers" and "fighting
    // blockers" values, one grid search per bot and entry per second, never a search of its own inside a candidate loop.
    // `runOrderLiftsHold`: any explicit order lifts a hold_kill or gate_hold row. The boss plan passes false: it also picks while the
    // bot-led run's own order stands, and that order is not the player's word to break the hold.
    bool HeldDpsTarget(PlayerbotAI* ai, Player* bot, Unit* unit, bool runOrderLiftsHold = true)
    {
        if (!unit || !ai || !bot)
            return false;
        // #1049: a unit the member would have to leave the fight tether's bound (30 yd of the tank) to reach is no pick.
        if (ai::FightTetherHoldsTarget(ai, bot, unit, -1.0f))
            return true;
        // A ranged_only row's subject stands out of this melee bot's reach: it is left for the adds, exactly like a
        // held boss entry (the helper carries the kind's own key and the melee role gate).
        if (IsRangedOnlyHeld(ai, bot, unit))
            return true;
        // A dps_hold_after hold is the aura-tactics key's own rule and lives beside this one (IsDpsHeld): the subject
        // of an active hold is skipped exactly like a held boss entry, so no free DPS bot starts on it.
        if (IsDpsHeld(ai, bot, unit))
            return true;
        const BossTacticTable& table = GetBossTactics();
        if (!table.HasMap(bot->GetMapId()))
            return false;
        const std::vector<BossTacticRow>* rows = table.Rows(bot->GetMapId(), unit->GetEntry());
        if (!rows)
            return false;
        ActiveBossRows active;
        active.reserve(rows->size());
        bool holdRow = false;
        bool pacedRow = false;
        bool gateRow = false;
        for (const BossTacticRow& row : *rows)
        {
            // gate_hold is its own key's: with it off the rows are not read here either (the fight scan drops them too).
            if (row.kind == BossTacticKind::GateHold && !sPlayerbotAIConfig.dungeonRunGateHold)
                continue;
            active.push_back(&row);
            holdRow = holdRow || row.kind == BossTacticKind::HoldKill;
            pacedRow = pacedRow || row.kind == BossTacticKind::OneAtATime;
            gateRow = gateRow || row.kind == BossTacticKind::GateHold;
        }
        if (!holdRow && !pacedRow && !gateRow)
            return false;
        if (!ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT))
            return false;
        if (PlayerbotAI::IsTank(bot) || PlayerbotAI::IsHeal(bot))
            return false;
        AiObjectContext* context = ai->GetAiObjectContext();
        ObjectGuid const orderedGuid = context->GetValue<ObjectGuid>("explicit attack target")->Get();
        const bool ordered = !orderedGuid.IsEmpty() &&
            (runOrderLiftsHold || orderedGuid != context->GetValue<ObjectGuid>("automated attack target")->Get());
        // one_at_a_time: an explicit order does not lift it, so a focus-ordered bot is not the fourth on the same
        // Servant either. The pick itself stays attackable (it is what everyone is sent to).
        if (pacedRow && OneAtATimeHolds(SoleKillGuid(ai, unit->GetEntry()), TortoiseBots::guid::Key(unit->GetGUID())))
            return true;
        if (ordered)
            return false;
        const auto countNear = [ai](std::uint32_t entry) { return HoldKillBlockers(ai, entry); };
        const auto countFighting = [ai](const BossTacticRow& row)
        { return GateHoldFighters(ai, row.targetEntry, GateHoldRadius(row.windowSec)); };
        return DpsLeavesAlone(true, active, unit->GetEntry(), static_cast<int>(unit->GetHealthPct()), countNear,
                              countFighting);
    }

    // mod-playerbots DPS target tournament (LD-1/LD-4): lifetime buckets per
    // bot type instead of flat least-HP, CC-moon skip, skull snap. The
    // group-tank follow above stays: vanilla threat punishes independent
    // picks pulling aggro (LD-2 deliberately not ported).
    class DpsTournamentStrategy : public FindNonCcTargetStrategy
    {
    public:
        explicit DpsTournamentStrategy(PlayerbotAI* ai, float groupDps, bool skullAllowed = true)
            : FindNonCcTargetStrategy(ai), groupDps(groupDps), foundHighPriority(false), skullAllowed(skullAllowed) {}
        using FindNonCcTargetStrategy::IsCcTarget;

    protected:
        // LD-4 skull snap (donor FindTargetStrategy::IsHighPriority,
        // TargetValue.cpp:124-133): a skull marked mid-fight pulls DPS off
        // the current mob at once; the sticky flag holds it for the rest of
        // the tournament. The `prioritized targets` half has no equivalent
        // here — skull only. While the group tank fights another mob the
        // snap stands down (SkullYieldsToTank): the tank's target is the pick.
        bool IsHighPriority(Unit* attacker)
        {
            Group* group = ai->GetBot()->GetGroup();
            if (!group)
                return false;
            ObjectGuid guid = group->GetTargetIcon(7);
            return !guid.IsEmpty() && attacker->GetGUID() == guid;
        }

        bool CheckSkull(Unit* attacker)
        {
            if (!skullAllowed)
                return false;
            if (foundHighPriority)
                return true;
            if (IsHighPriority(attacker))
            {
                result = attacker;
                foundHighPriority = true;
                return true;
            }
            return false;
        }

        float Lifetime(Unit* unit) const
        {
            return groupDps > 0.0f ? (float)unit->GetHealth() / groupDps : 1000000.0f;
        }

        bool InRange(Unit* unit) const
        {
            float range = ai->IsRanged(ai->GetBot())
                ? sPlayerbotAIConfig.spellDistance
                : sPlayerbotAIConfig.meleeDistance;
            return ai->GetBot()->GetDistance(unit) < range + 5.0f;
        }

        Unit* CurrentTarget() const
        {
            return ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get();
        }

        float groupDps;
        bool foundHighPriority;
        bool skullAllowed;
    };

    // Caster: skip CC-moon, prefer 5-30 s in range (sub-5 s ranks second,
    // never skipped), don't switch when everything is nearly dead (donor).
    class CasterDpsStrategy : public DpsTournamentStrategy
    {
    public:
        CasterDpsStrategy(PlayerbotAI* ai, float groupDps, bool skullAllowed = true)
            : DpsTournamentStrategy(ai, groupDps, skullAllowed) {}

        void CheckAttacker(Unit* attacker, ThreatManager*) override
        {
            if (!attacker || attacker->IsPlayer() || !attacker->IsAlive() || IsCcTarget(attacker) ||
                FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, attacker) ||
                IsWastedDpsTarget(ai, attacker) || HeldDpsTarget(ai, ai->GetBot(), attacker) ||
                RunnerNotPicked(ai, ai->GetBot(), attacker) ||
                KillWakesPack(ai, ai->GetBot(), attacker))
                return;
            if (CheckSkull(attacker))
                return;
            if (!result || IsBetter(attacker, result))
                result = attacker;
        }

        bool IsBetter(Unit* newUnit, Unit* oldUnit)
        {
            int newLevel = CasterTargetBucket(Lifetime(newUnit), InRange(newUnit));
            int oldLevel = CasterTargetBucket(Lifetime(oldUnit), InRange(oldUnit));
            if (newLevel != oldLevel)
                return newLevel > oldLevel;

            float newTime = Lifetime(newUnit);
            float oldTime = Lifetime(oldUnit);
            if (newLevel % 10 == 2 || newLevel % 10 == 0)
                return newTime < oldTime;

            Unit* current = CurrentTarget();
            if (current == newUnit)
                return true;
            if (current == oldUnit)
                return false;
            return newTime > oldTime;
        }
    };

    // General: in range + lowest lifetime, else closest (donor lines 158-215).
    class GeneralDpsStrategy : public DpsTournamentStrategy
    {
    public:
        GeneralDpsStrategy(PlayerbotAI* ai, float groupDps, bool skullAllowed = true)
            : DpsTournamentStrategy(ai, groupDps, skullAllowed) {}

        void CheckAttacker(Unit* attacker, ThreatManager*) override
        {
            if (!attacker || attacker->IsPlayer() || !attacker->IsAlive() || IsCcTarget(attacker) ||
                FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, attacker) ||
                IsWastedDpsTarget(ai, attacker) || HeldDpsTarget(ai, ai->GetBot(), attacker) ||
                RunnerNotPicked(ai, ai->GetBot(), attacker) ||
                KillWakesPack(ai, ai->GetBot(), attacker))
                return;
            if (CheckSkull(attacker))
                return;
            if (!result || IsBetter(attacker, result))
                result = attacker;
        }

        bool IsBetter(Unit* newUnit, Unit* oldUnit)
        {
            int newLevel = GeneralTargetBucket(InRange(newUnit));
            int oldLevel = GeneralTargetBucket(InRange(oldUnit));
            if (newLevel != oldLevel)
                return newLevel > oldLevel;
            if (newLevel == 10)
                return Lifetime(newUnit) < Lifetime(oldUnit);
            return ai->GetBot()->GetDistance(newUnit) < ai->GetBot()->GetDistance(oldUnit);
        }
    };

    // Combo (rogue / cat): stick the combo target, else lowest in range
    // (donor lines 218-279).
    class ComboDpsStrategy : public DpsTournamentStrategy
    {
    public:
        ComboDpsStrategy(PlayerbotAI* ai, float groupDps, bool skullAllowed = true)
            : DpsTournamentStrategy(ai, groupDps, skullAllowed) {}

        void CheckAttacker(Unit* attacker, ThreatManager*) override
        {
            if (!attacker || attacker->IsPlayer() || !attacker->IsAlive() || IsCcTarget(attacker) ||
                FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, attacker) ||
                IsWastedDpsTarget(ai, attacker) || HeldDpsTarget(ai, ai->GetBot(), attacker) ||
                RunnerNotPicked(ai, ai->GetBot(), attacker) ||
                KillWakesPack(ai, ai->GetBot(), attacker))
                return;
            if (CheckSkull(attacker))
                return;
            if (!result || IsBetter(attacker, result))
                result = attacker;
        }

        bool IsBetter(Unit* newUnit, Unit* oldUnit)
        {
            int newLevel = GeneralTargetBucket(InRange(newUnit));
            int oldLevel = GeneralTargetBucket(InRange(oldUnit));
            if (newLevel != oldLevel)
                return newLevel > oldLevel;

            Player* bot = ai->GetBot();
            if (newLevel == 10)
            {
                Unit* comboUnit = ai->GetUnit(bot->GetClassicComboTarget());
                if (newUnit == comboUnit)
                    return true;
                return Lifetime(newUnit) < Lifetime(oldUnit);
            }
            return bot->GetDistance(newUnit) < bot->GetDistance(oldUnit);
        }
    };

    bool IsComboBot(PlayerbotAI* ai, Player* bot)
    {
        if (bot->GetClass() == CLASS_ROGUE)
            return true;
        return bot->GetClass() == CLASS_DRUID && ai->HasAura("cat form", bot);
    }

    bool IsCasterBot(PlayerbotAI* ai, Player* bot)
    {
        return ai->IsRanged(bot) && bot->GetClass() != CLASS_HUNTER;
    }

    unsigned NearGroupCount(PlayerbotAI* ai, Player* bot)
    {
        unsigned count = 1;
        if (Group* group = bot->GetGroup())
        {
            for (Player* member : LiveGroupMembers(group))
            {
                if (!member || member == bot || !member->IsInWorld())
                    continue;
                if (member->GetMapId() != bot->GetMapId())
                    continue;
                if (member->GetDistance(bot) > sPlayerbotAIConfig.sightDistance)
                    continue;
                ++count;
            }
        }
        return count;
    }

    bool IsAttackedByParty(Unit* target, Group* group)
    {
        for (Player* member : LiveGroupMembers(group))
        {
            if (member->GetVictim() == target)
                return true;

            Unit* pet = member->GetPet();
            if (pet && pet->GetVictim() == target)
                return true;
        }

        return false;
    }

    Unit* GetGroupTankTarget(PlayerbotAI* ai, Player** tankOut = nullptr)
    {
        if (tankOut)
            *tankOut = nullptr;
        Player* bot = ai ? ai->GetBot() : nullptr;
        Group* group = bot ? bot->GetGroup() : nullptr;
        if (!bot || !group)
            return nullptr;

        PlayerbotAIStorage& storage = PlayerbotAIStorage::Instance();
        Player* master = ai->GetMaster();
        bool useHumanMasterTarget = master && master != bot && master->GetGroup() == group &&
            !storage.GetAI(master) && PlayerbotAI::IsTank(master);
        Player* tank = useHumanMasterTarget ? master : nullptr;

        if (!tank)
        {
            for (Player* member : LiveGroupMembers(group))
            {
                if (!storage.GetAI(member) || !PlayerbotAI::IsTank(member))
                    continue;

                tank = member;
                break;
            }
        }

        if (!tank)
            return nullptr;
        if (tankOut)
            *tankOut = tank;

        Unit* target = useHumanMasterTarget
            ? ai->GetUnit(master->GetTarget())
            : tank->GetVictim();
        // The friendly quest-giver rule (the one every picker asks): the tank's mere selection of a neutral or
        // friendly quest giver is no assist target; the facts keep him valid once he hits the group or the
        // player/tank really fights him (that member's own victim).
        if (AttackersValue::FriendlyQuestGiverBlocked(target, bot))
            return nullptr;
        if (!target || !sServerFacade.IsAlive(target) ||
            !PossibleAttackTargetsValue::IsValid(target, bot, sPlayerbotAIConfig.sightDistance, false, false) ||
            !bot->IsWithinLOSInMap(target) ||
            (!target->IsInCombat() && !IsAttackedByParty(target, group)) ||
            PossibleAttackTargetsValue::LeftAsImmune(target, bot))
            return nullptr;

        // The tank's victim skips the attackers list, so a mob this bot set
        // aside in a creature aura keep-out came straight back here (the
        // tank holds it in the ring): hold 3 s, set aside, re-pick, all
        // fight. Refuse it until the set-aside runs out.
        if (AttackersValue::IsKeepoutSetAside(target, bot))
            return nullptr;

        return target;
    }

    // #846's yield answer for one group skull: with the key on, the run's own skull stays while its victim is another
    // living tank of the group than the one being assisted.
    bool SkullDefersToTank(PlayerbotAI* ai, Group* group, ObjectGuid const& skullGuid, Unit* tankTarget,
        Player* assistedTank)
    {
        Unit* const skullUnit = !skullGuid.IsEmpty() && ai ? ai->GetUnit(skullGuid) : nullptr;
        Unit* const victim = skullUnit && skullUnit->IsAlive() ? skullUnit->GetVictim() : nullptr;
        Player* const victimPlayer = victim ? victim->ToPlayer() : nullptr;
        bool const heldByOther = ai::SkullHeldByOtherLivingTank(
            victimPlayer && group && victimPlayer->GetGroup() == group,
            victimPlayer && victimPlayer->IsAlive(),
            victimPlayer && PlayerbotAI::IsTank(victimPlayer),
            victimPlayer && victimPlayer == assistedTank);
        bool const runMark = group && !skullGuid.IsEmpty() && TortoiseBots::bossplan::IsRunMark(group, skullGuid);
        return ai::SkullYieldsToTank(true, tankTarget != nullptr, tankTarget && tankTarget->GetGUID() == skullGuid,
            runMark, heldByOther, sPlayerbotAIConfig.dungeonRunSkullStaysOnHeldUnit);
    }

    // The bot's own "tank target" value answers whether he takes a tank's reach enemy instead of `focus`.
    Unit* TankReachFollowEnemy(AiObjectContext* context, Unit* focus)
    {
        TankTargetValue* const own = dynamic_cast<TankTargetValue*>(context->GetValue<Unit*>("tank target"));
        return own ? own->FollowReachEnemy(focus) : nullptr;
    }

    ai::RunnerGuardScope RunnerGuardScopeOf(PlayerbotAI* ai, Player* bot)
    {
        return ai::RunnerGuardScopeFor(TortoiseBots::run::RunnerGuardOfMember(bot),
            TortoiseBots::DungeonRun::Tuning().playerRunnerGuard, [ai] { return ai->InPlayerLedDungeon(); });
    }

    bool RunPackBlocksRunner(PlayerbotAI* ai, Player* bot, Unit* unit,
        ai::RunnerGuardScope scope = ai::RunnerGuardScope::Run)
    {
        if (!ai || !bot || !unit)
            return false;
        std::vector<ai::RunnerPackReach> packs;
        bool const runOnly = scope != ai::RunnerGuardScope::PlayerDungeon;
        if (!TortoiseBots::run::RunnerPacksOfMember(bot, unit, packs, runOnly))
            return false;
        auto const pulled = [ai](std::uint64_t guid) { return InThisFight(ai, guid); };
        return ai::RunnerBesidePack(TortoiseBots::guid::Key(unit->GetGUID()), unit->GetPositionX(),
            unit->GetPositionY(), unit->GetPositionZ(), packs, pulled);
    }

    // Whether `bot` hits `unit` from where it stands.
    bool HitsFromHere(PlayerbotAI* ai, Player* bot, Unit* unit)
    {
        return bot->IsWithinLOSInMap(unit) &&
            (ai->IsRanged(bot) ? bot->GetDistance(unit) <= ai->GetRange("spell") : bot->IsWithinMeleeRange(unit));
    }

    // What the fight holds besides a runner (ai::RunnerGuardScene): mobs on healers, and mobs that are not nearly dead.
    struct FightShape
    {
        unsigned onHealers = 0;
        unsigned toKeep = 0;
    };

    bool OnHealer(Unit* mob)
    {
        Unit* const victim = mob->GetVictim();
        Player* const player = victim ? victim->ToPlayer() : nullptr;
        return player && PlayerbotAI::IsHeal(player);
    }

    FightShape ReadFightShape(PlayerbotAI* ai)
    {
        FightShape shape;
        for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || !unit->IsAlive() || unit->IsPlayer() ||
                PossibleAttackTargetsValue::HasBreakableCC(unit, ai->GetBot()))
                continue;
            if (OnHealer(unit))
                ++shape.onHealers;
            if (unit->GetHealthPct() >= ai::kRunnerFinishHealthPct)
                ++shape.toKeep;
        }
        return shape;
    }

    // The guard's read of one attacker: what is seen, and whether the data says it will run.
    ai::RunnerFacts GuardMobFacts(PlayerbotAI* ai, Player* bot, Unit* unit, GeneralDpsStrategy& ccProbe, bool& canFlee)
    {
        ai::RunnerFacts facts;
        facts.alive = unit->IsAlive();
        facts.inPartyFight = true;
        facts.running = AttackersValue::IsRunningMob(unit);
        facts.healthPct = unit->GetHealthPct();
        facts.distance = bot->GetDistance(unit);
        facts.feared = unit->HasAuraType(SPELL_AURA_MOD_FEAR);
        facts.ccTarget = unit == ai->GetAiObjectContext()->GetValue<Unit*>("cc target")->Get() || ccProbe.IsCcTarget(unit);
        canFlee = !facts.running && facts.healthPct < ai::kRunnerFinishHealthPct && TortoiseBots::run::UnitCanFlee(unit);
        return facts;
    }

    // A run leader's chase order on a runner that has run past the runner leash from where this step's fight started,
    // or that has a live unpulled pack by its way: the run's own chase is bounded the same way (DungeonRun::
    // FleeFinishTarget, FleeChaseIntoPack), so the order is let go there rather than walking the party into the pack
    // the runner runs to. A player's order is always obeyed, and a bot with no running run is not bounded by it (the
    // leash is the run's rule, not every group's).
    bool RunChaseLetGo(PlayerbotAI* ai, Player* bot, Unit* target)
    {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        if (!target || !AttackersValue::IsRunningMob(target) || target->GetHealthPct() >= ai::kRunnerFinishHealthPct ||
            !TortoiseBots::run::FightAnchorOfMember(bot, ax, ay, az))
            return false;
        // TortoiseBots.Run.RunnerGuard: a shot from where the bot stands is no chase.
        if (TortoiseBots::run::RunnerGuardOfMember(bot) && HitsFromHere(ai, bot, target))
            return false;
        if (RunPackBlocksRunner(ai, bot, target))
            return true;
        float const dx = target->GetPositionX() - ax;
        float const dy = target->GetPositionY() - ay;
        float const dz = target->GetPositionZ() - az;
        return std::sqrt(dx * dx + dy * dy + dz * dz) > ai::kRunnerFightLeashYd;
    }

    // Finish a mob of the party's fight that runs away at low health
    // (RunnerFinishPolicy): ranged in range, melee and the tank on a short leash
    // from where the fight started; during a hold ("stay") only what the bot
    // reaches from its spot. The current target wins a tie, so a runner is never
    // dropped for a fresh mob. Reads the cached attackers list only.
    Unit* FinishRunnerTarget(PlayerbotAI* ai, Player* bot, Unit* current, GeneralDpsStrategy& ccProbe)
    {
        using TortoiseBots::RunnerWatch::RunnerNote;
        ai::RunnerChaser chaser;
        chaser.healer = PlayerbotAI::IsHeal(bot);
        if (chaser.healer)
            return nullptr;
        chaser.tank = PlayerbotAI::IsTank(bot);
        chaser.ranged = ai->IsRanged(bot);
        chaser.holding = ai->HasStrategy("stay", BotState::BOT_STATE_COMBAT);
        chaser.spellRange = ai->GetRange("spell");
        chaser.meleeReach = sPlayerbotAIConfig.meleeDistance + 5.0f;

        // The run's step anchor bounds the chase, kept for the whole step so a chase that re-enters combat does not
        // slide the leash forward; a bot outside a run has no such bound (its own fight is enough).
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        bool const runBound = TortoiseBots::run::FightAnchorOfMember(bot, ax, ay, az);

        auto const scope = bot != ai->GetMaster() ? RunnerGuardScopeOf(ai, bot) : ai::RunnerGuardScope::Off;
        bool const guard = scope != ai::RunnerGuardScope::Off;
        bool const noteRefusals = guard && TortoiseBots::run::BotInLiveRun(bot);
        FightShape const shape = guard ? ReadFightShape(ai) : FightShape();
        Unit* const ccTarget = ai->GetAiObjectContext()->GetValue<Unit*>("cc target")->Get();
        Unit* best = nullptr;
        ai::RunnerFacts bestFacts;
        for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
        {
            Unit* unit = ai->GetUnit(guid);
            if (!unit || unit->IsPlayer() || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId())
                continue;
            auto const refuse = [&](char const* reason)
            {
                if (noteRefusals && unit->GetHealthPct() < ai::kRunnerFinishHealthPct &&
                    AttackersValue::IsRunningMob(unit))
                    TortoiseBots::run::NoteRunnerGuard(bot, guid, RunnerNote::FinishRefused, 0, reason);
            };
            if (FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, unit))
            {
                refuse("veto: crowd control");
                continue;
            }
            // `.tb ignore`: a listed mob is never chased down, even running - unless it is attacking the party (it attacks -> the bots defend).
            if (TortoiseBots::i13::IsIgnored(bot, guid) && !PossibleAttackTargetsValue::IgnoredMobAttacksParty(unit, bot))
            {
                refuse("veto: ignored enemy");
                continue;
            }
            ai::RunnerFacts facts;
            facts.alive = unit->IsAlive();
            facts.inPartyFight = true;
            facts.running = AttackersValue::IsRunningMob(unit);
            facts.dropYd = AttackersValue::RunnerDropYd(unit, bot);
            facts.letGo = AttackersValue::RunnerLetGoAtLedge(unit, bot);
            facts.feared = unit->HasAuraType(SPELL_AURA_MOD_FEAR);
            facts.healthPct = unit->GetHealthPct();
            facts.distance = bot->GetDistance(unit);
            if (runBound)
            {
                float const dx = unit->GetPositionX() - ax;
                float const dy = unit->GetPositionY() - ay;
                float const dz = unit->GetPositionZ() - az;
                facts.anchorDistance = std::sqrt(dx * dx + dy * dy + dz * dz);
            }
            facts.ccTarget = unit == ccTarget || ccProbe.IsCcTarget(unit);
            // TortoiseBots.Run.RunnerGuard: a mob the data says will run is finished before it does.
            bool const canFlee = guard && !facts.running && facts.healthPct < ai::kRunnerFinishHealthPct &&
                TortoiseBots::run::UnitCanFlee(unit);
            if (!ai::GuardedRunner(facts, canFlee))
            {
                refuse("no target");
                continue;
            }
            // A live unpulled pack by its way: no chase (the run's own flee guard, the same rule and the same read).
            if (runBound || guard)
                facts.besidePack = RunPackBlocksRunner(ai, bot, unit, scope);
            // #947 (liquid r2): no pick for a runner the reach action would not chase (RunnerNotPicked), asked only for one that
            // passed every other test.
            facts.chaseVetoed = RunnerNotPicked(ai, bot, unit);
            if (guard)
            {
                ai::RunnerGuardScene scene;
                scene.besidePack = facts.besidePack;
                scene.inReach = HitsFromHere(ai, bot, unit);
                scene.healerHit = shape.onHealers > (OnHealer(unit) ? 1u : 0u);
                scene.othersToKeep = shape.toKeep > 0;
                scene.wakesPack = !scene.inReach && KillWakesPack(ai, bot, unit);
                if (!ai::ShouldFinishGuardedRunner(facts, chaser, canFlee, scene))
                {
                    if (chaser.tank && scene.othersToKeep)
                        refuse("veto: tank holds other enemies");
                    else if (facts.letGo)
                        refuse("veto: ledge");
                    else if (scene.healerHit)
                        refuse("veto: protect healer");
                    else if (scene.wakesPack || (facts.running && scene.besidePack))
                        refuse("veto: nearby pack");
                    else if (facts.chaseVetoed)
                        refuse("veto: chase safety");
                    else if (facts.anchorDistance > ai::kRunnerFightLeashYd)
                        refuse("veto: fight leash");
                    else
                        refuse("out of range");
                    continue;
                }
            }
            else if (!ai::ShouldFinishRunner(facts, chaser))
                continue;
            if (IsWastedDpsTarget(ai, unit) || HeldDpsTarget(ai, bot, unit) ||
                AttackersValue::IsKeepoutSetAside(unit, bot))
            {
                refuse("veto: damage target safety");
                continue;
            }
            if (chaser.ranged && !bot->IsWithinLOSInMap(unit))
            {
                refuse("not in sight");
                continue;
            }
            if (!best || ai::RunnerBetter(facts, unit == current, bestFacts, best == current))
            {
                best = unit;
                bestFacts = facts;
            }
        }
        return best;
    }
}

namespace
{
    // The guard has a say on this bot's way to `target`: it runs, the guard is on, and no player ordered this attack.
    ai::RunnerGuardScope GuardedChaseScope(PlayerbotAI* ai, Player* bot, Unit* target)
    {
        if (!ai || !bot || !target || bot == ai->GetMaster() || !AttackersValue::IsRunningMob(target))
            return ai::RunnerGuardScope::Off;
        auto const scope = RunnerGuardScopeOf(ai, bot);
        if (scope == ai::RunnerGuardScope::Off)
            return scope;
        ObjectGuid const ordered = ai->GetAiObjectContext()->GetValue<ObjectGuid>("explicit attack target")->Get();
        return ordered == target->GetGUID() && ai::TargetOrderedByPlayer(ai, bot) ? ai::RunnerGuardScope::Off : scope;
    }
}

bool ai::RunnerGuardBeside(PlayerbotAI* ai, Player* bot, Unit* target)
{
    auto const scope = GuardedChaseScope(ai, bot, target);
    return scope != ai::RunnerGuardScope::Off && RunPackBlocksRunner(ai, bot, target, scope);
}

bool ai::RunnerGuardStopsWalk(PlayerbotAI* ai, Player* bot, Unit* target)
{
    auto const scope = GuardedChaseScope(ai, bot, target);
    if (scope == ai::RunnerGuardScope::Off || HitsFromHere(ai, bot, target))
        return false;
    // The tank keeps the others and his stand: a nearly dead runner is the damage dealers'.
    bool const tankHolds = PlayerbotAI::IsTank(bot) &&
        target->GetHealthPct() < ai::kRunnerFinishHealthPct && ReadFightShape(ai).toKeep;
    bool const stopped = tankHolds || RunPackBlocksRunner(ai, bot, target, scope);
    if (stopped)
        TortoiseBots::run::NoteRunnerGuard(bot, target->GetGUID(), TortoiseBots::RunnerWatch::RunnerNote::HeldBack);
    return stopped;
}

Unit* ai::RunnerGuardSlowTarget(PlayerbotAI* ai, Player* bot)
{
    if (!ai || !bot || bot == ai->GetMaster() || PlayerbotAI::IsHeal(bot) ||
        RunnerGuardScopeOf(ai, bot) == ai::RunnerGuardScope::Off)
        return nullptr;
    // The tank keeps the others. A mob on a healer forbids no slow: a slow walks nowhere.
    if (PlayerbotAI::IsTank(bot) && ReadFightShape(ai).toKeep)
        return nullptr;
    GeneralDpsStrategy ccProbe(ai, 0.0f);
    Unit* best = nullptr;
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        Unit* unit = ai->GetUnit(guid);
        if (!unit || unit->IsPlayer() || !unit->IsInWorld() || unit->GetMapId() != bot->GetMapId() ||
            unit->GetHealthPct() >= (best ? best->GetHealthPct() : ai::kRunnerFinishHealthPct))
            continue;
        bool canFlee = false;
        ai::RunnerFacts const facts = GuardMobFacts(ai, bot, unit, ccProbe, canFlee);
        if (!ai::GuardedRunner(facts, canFlee) || facts.distance > ai->GetRange("spell") ||
            !bot->IsWithinLOSInMap(unit) || unit->HasAuraType(SPELL_AURA_MOD_DECREASE_SPEED) ||
            unit->HasAuraType(SPELL_AURA_MOD_STUN) || unit->HasAuraType(SPELL_AURA_MOD_ROOT) ||
            PossibleAttackTargetsValue::HasBreakableCC(unit, bot) || HeldDpsTarget(ai, bot, unit) ||
            (TortoiseBots::i13::IsIgnored(bot, guid) && !PossibleAttackTargetsValue::IgnoredMobAttacksParty(unit, bot)))
            continue;
        best = unit;
    }
    return best;
}

bool ai::RunnerGuardNovaSafe(PlayerbotAI* ai, Player* bot)
{
    auto const scope = RunnerGuardScopeOf(ai, bot);
    if (scope == ai::RunnerGuardScope::Off)
        return false;
    // The raw cast has none of the AoE action's own checks: never over a sheep.
    for (ObjectGuid const& guid : ai->GetAiObjectContext()->GetValue<std::list<ObjectGuid>>("attackers")->Get())
    {
        Unit* unit = ai->GetUnit(guid);
        if (unit && bot->GetDistance(unit) <= ai::kRunnerNovaRadiusYd + ai::kRunnerNovaMarginYd &&
            PossibleAttackTargetsValue::HasBreakableCC(unit, bot))
            return false;
    }
    std::vector<ai::RunnerPackReach> packs;
    bool const runOnly = scope != ai::RunnerGuardScope::PlayerDungeon;
    if (!TortoiseBots::run::RunnerPacksOfMember(bot, bot, packs, runOnly))
        return false; // unread: no nova
    auto const pulled = [ai](std::uint64_t guid) { return InThisFight(ai, guid); };
    return ai::RunnerNovaSafe(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), packs, pulled);
}

bool ai::TargetPickedByHardRule(PlayerbotAI* ai, Player* bot)
{
    if (GetFankrissDpsTarget(ai) || GetFankrissSpawnTarget(ai) || GetViscidusCombatTarget(ai) ||
        AttackersValue::CharmedAllyDamageBreakTarget(ai, bot) || FourHorsemenRotationTarget(ai, bot))
        return true;
    if (!sPlayerbotAIConfig.dungeonRunLinkedDeath || !ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT))
        return false;
    // A released group without a burn order picks nobody any more.
    BossLinkedDeathScan const scan = ScanBossLinkedDeath(ai, bot);
    return scan.active && ((!scan.released && !scan.latched) || !scan.order.empty());
}

bool ai::TargetOrderedByPlayer(PlayerbotAI* ai, Player* bot)
{
    AiObjectContext* context = ai->GetAiObjectContext();
    ObjectGuid const guid = context->GetValue<ObjectGuid>("explicit attack target")->Get();
    if (guid.IsEmpty() || guid == context->GetValue<ObjectGuid>("automated attack target")->Get())
        return false;
    // The order ends with its target: the same test as GetExplicitAttackTarget.
    Unit* const target = ai->GetUnit(guid);
    return target && PossibleAttackTargetsValue::IsValid(target, bot, sPlayerbotAIConfig.reactDistance, false, false) &&
        !OrderedOneAtATimeNonPick(ai, bot, target);
}

bool ai::TargetMarkedByPlayer(PlayerbotAI* ai, Player* bot, bool& yieldsToTank)
{
    yieldsToTank = false;
    Group* const group = bot->GetGroup();
    RtiTargetValue* const focus =
        dynamic_cast<RtiTargetValue*>(ai->GetAiObjectContext()->GetValue<Unit*>("rti target"));
    Unit* const marked = group && focus ? focus->CalculateFocus() : nullptr;
    if (!marked || TortoiseBots::bossplan::IsRunMark(group, marked->GetGUID()) ||
        AttackersValue::IgnoresTrainingDummy(marked, bot) || AttackersValue::IsKeepoutSetAside(marked, bot) ||
        HeldDpsTarget(ai, bot, marked))
        return false;
    if (marked->GetGUID() == group->GetTargetIcon(7))
    {
        Player* assistedTank = nullptr;
        Unit* const tankTarget = GetGroupTankTarget(ai, &assistedTank);
        yieldsToTank = SkullDefersToTank(ai, group, marked->GetGUID(), tankTarget, assistedTank);
    }
    return true;
}

void ai::BeginDamageDealerPick()
{
    g_packSafeBudget = ai::kPackSafeSightBudget;
}

char const* ai::DamageDealerRefusal(PlayerbotAI* ai, Player* bot, Unit* unit)
{
    if (!unit || !unit->IsAlive() || unit->IsPlayer() || !bot->IsValidAttackTarget(unit))
        return "not-attackable";
    if (PossibleAttackTargetsValue::HasBreakableCC(unit, bot) || PossibleAttackTargetsValue::HasUnBreakableCC(unit, bot))
        return "crowd-control";
    // InvalidTargetValue drops it: the plan must not pick it again.
    if (PossibleAttackTargetsValue::LeftAsImmune(unit, bot))
        return "immune";
    if (!PossibleAttackTargetsValue::IsValid(unit, bot, sPlayerbotAIConfig.reactDistance, false, false))
        return "no-valid-target";
    if (AttackersValue::IgnoreTarget(unit, bot))
        return "unreachable";
    if (!bot->IsWithinLOSInMap(unit) && ai->GetAiObjectContext()->GetValue<Unit*>("current target")->Get() != unit)
        return "no-sight";
    GeneralDpsStrategy ccProbe(ai, 0.0f);
    if (ccProbe.IsCcTarget(unit) || FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, unit))
        return "crowd-control";
    if (IsWastedDpsTarget(ai, unit))
        return "spared";
    if (HeldDpsTarget(ai, bot, unit, false))
        return "held";
    if (RunnerNotPicked(ai, bot, unit))
        return "runs-away";
    return KillWakesPack(ai, bot, unit) ? "wakes-pack" : nullptr;
}

static Unit* PlayerChaseRangedTarget(PlayerbotAI* ai, Player* bot)
{
    if (!PlayerChaseLeader(ai, bot) || !ai->IsRanged(bot) || PlayerbotAI::IsHeal(bot) || PlayerbotAI::IsTank(bot))
        return nullptr;
    auto* const context = ai->GetAiObjectContext();
    CcGuard cc(ai);
    for (ObjectGuid const& guid : context->GetValue<std::list<ObjectGuid>>("possible attack targets")->Get())
    {
        Unit* const target = ai->GetUnit(guid);
        if (!PlayerChaseCandidate(target) || !target->IsAlive() || bot->GetDistance(target) > ai->GetRange("spell") ||
            !bot->IsWithinLOSInMap(target, LINEOFSIGHT_ALL_CHECKS) || HeldDpsTarget(ai, bot, target) ||
            AttackersValue::IsKeepoutSetAside(target, bot) ||
            cc.IsHeldCcMark(target) || PossibleAttackTargetsValue::LeftAsImmune(target, bot) ||
            FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, target))
            continue;
        if (AttackersValue::IsRunningMob(target))
            return target;
        for (Player* member : LiveGroupMembers(bot->GetGroup()))
            if (member != bot && member->IsAlive() && member->FindMap() == bot->FindMap())
                if (PlayerbotAI* const memberAi = PlayerbotAIStorage::Instance().GetAI(member);
                    memberAi && PlayerChaseHeld(memberAi, member, target))
                    return target;
    }
    return nullptr;
}

Unit* DpsTargetValue::PickTournament(bool skullAllowed, std::list<ObjectGuid> const* candidates)
{
    unsigned const nearCount = NearGroupCount(ai, bot);
    float const groupDps = AI_VALUE(float, "estimated group dps");
    if (nearCount > 3 && IsCasterBot(ai, bot))
    {
        CasterDpsStrategy strategy(ai, groupDps, skullAllowed);
        return FindTarget(&strategy, candidates);
    }
    if (nearCount > 3 && IsComboBot(ai, bot))
    {
        ComboDpsStrategy strategy(ai, groupDps, skullAllowed);
        return FindTarget(&strategy, candidates);
    }
    GeneralDpsStrategy strategy(ai, groupDps, skullAllowed);
    return FindTarget(&strategy, candidates);
}

Unit* DpsTargetValue::PickEngagedTarget(std::list<ObjectGuid> const& candidates)
{
    if (TortoiseBots::run::GuidePlayerOf(bot))
        return nullptr;
    g_packSafeBudget = ai::kPackSafeSightBudget;
    if (sPlayerbotAIConfig.dungeonRunLinkedDeath && ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT) &&
        !PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) && ScanBossLinkedDeath(ai, bot).active)
        return nullptr; // The linked group's own pick owns the order of kills.
    return PickTournament(true, &candidates);
}

Unit* DpsTargetValue::Calculate()
{
    g_packSafeBudget = ai::kPackSafeSightBudget;
    auto const pick = [&](Unit* unit, targetchange::TargetPick rule) -> Unit*
    {
        if (Unit* const standIn = PlayerChaseStandIn(ai, bot, unit))
        {
            unit = standIn;
            rule = targetchange::TargetPick::Tournament;
        }
        if (unit)
            NoteTargetPick(ai, lastTargetPick, unit, rule);
        return unit;
    };
    // An opted-in Fankriss DPS: a raid healer's bug, then the raid's one
    // shared Spawn inside the formation, win even over an old boss order.
    // Tanks, healers and DPS without a Fankriss role never get these picks.
    if (Unit* target = GetFankrissDpsTarget(ai))
        return pick(target, targetchange::TargetPick::FankrissDps);
    if (Unit* spawn = GetFankrissSpawnTarget(ai))
        if (spawn->GetEntry() == 15630)
            return pick(spawn, targetchange::TargetPick::FankrissSpawn);

    // Opt-in "viscidus glob focus" encounter selection (map 531): ahead of stale
    // explicit orders and raid marks, inactive everywhere else.
    if (Unit* viscidus = GetViscidusCombatTarget(ai)) return pick(viscidus, targetchange::TargetPick::Viscidus);

    // The player's boss plan. It answers only when no hard rule and no live player order comes first, so what is left below it are
    // the run's own orders and the default picks.
    if (Unit* planned = TortoiseBots::bossplan::PickKill(ai, bot).unit)
        return pick(planned, targetchange::TargetPick::Plan);

    // Explicit orders and raid marks remain ahead of tank assistance. A one_at_a_time non-pick is the one exception:
    // the ordered bot falls through to the normal pick, which converges on the sole pick with everyone else.
    // (No recursion: the non-pick falls through to the picks below, which never read the explicit target.) A run
    // leader's chase of a runner past its leash falls through too, to the picks below.
    if (Unit* explicitTarget = GetExplicitAttackTarget())
        if (!OrderedOneAtATimeNonPick(ai, bot, explicitTarget) && !RunChaseLetGo(ai, bot, explicitTarget))
        {
            // TortoiseBots.Run.TankTakesReachEnemy: a melee dealer who may not walk to the run's focus follows the tank.
            if (Unit* const enemy = TankReachFollowEnemy(context, explicitTarget))
                return pick(enemy, targetchange::TargetPick::Tank);
            return pick(explicitTarget, targetchange::TargetPick::Explicit);
        }

    // The player-tank guide: an enemy the bot may not harm yet is nobody's pick (his own order is above).
    if (Player* const guide = TortoiseBots::run::GuidePlayerOf(bot))
        return pick(ai::GuidePick(ai, bot, guide), targetchange::TargetPick::Guide);

    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot))
        if (Unit* charmed = AttackersValue::CharmedAllyDamageBreakTarget(ai, bot))
            return pick(charmed, targetchange::TargetPick::CharmedAlly);

    // A Four Horsemen mark carrier fights the horseman at its new corner
    // (a raid mark on another corner would walk it back into the mark).
    if (Unit* horseman = FourHorsemenRotationTarget(ai, bot))
        return pick(horseman, targetchange::TargetPick::Horsemen);

    // The die-together group, read once: the raid mark below has to know whether it names a held member, and the
    // group's pick further down reads the same scan. Only a free DPS bot takes part (never a tank or a healer): for
    // them the mark stands as it is.
    bool linked = sPlayerbotAIConfig.dungeonRunLinkedDeath &&
        ai->HasStrategy("boss tactics", BotState::BOT_STATE_COMBAT) && !PlayerbotAI::IsTank(bot) &&
        !PlayerbotAI::IsHeal(bot);
    BossLinkedDeathScan linkedScan;
    bool linkedHold = false; // the hold: another living member above param %, so the raid equalises
    if (linked)
    {
        linkedScan = ScanBossLinkedDeath(ai, bot);
        linked = linkedScan.active;
        // The release latch keeps the burn on after a member died while released, even if a heal or a raise puts a
        // member back above param % (BossTacticsPolicy's LinkedDeathLatchTick).
        linkedHold = linked && !linkedScan.released && !linkedScan.latched;
    }

    // A raid mark set aside in a creature aura keep-out falls through to
    // the next pick like the tank's victim below. A mark on a member the group holds falls through to the group's pick
    // for the same reason the tactic exists (that member has to live to the burn); an explicit attack order above is
    // the only thing that outranks the tactic, and a mark anywhere else still wins.
    Unit* rti = RtiTargetValue::CalculateFocus();
    if (rti && AttackersValue::IgnoresTrainingDummy(rti, bot)) rti = nullptr;   // a marked dummy is no pick without an order
    if (rti && PossibleAttackTargetsValue::LeftAsImmune(rti, bot)) rti = nullptr;   // the run's skull on an immune unit

    // #846: the tank's fight comes before the mark. With the group tank on a mob that is not the skull (or with the
    // skull on a pull target no tank holds), DPS assists the tank's target instead of the skull - the kill that keeps
    // the healer alive. The skull decides only when the tank's target is the skull itself or the tank has none. The
    // tournament's own skull snap reads the same answer (skullDefers), so it cannot pick the skull up again. The
    // tank's target is read here only when a skull could outrank it; the pick below reads it as before when not.
    // With DungeonRunSkullStaysOnHeldUnit and the run's own skull held by another living tank, it does not yield.
    Group* const dpsGroup = bot->GetGroup();
    ObjectGuid const skullGuid = dpsGroup ? dpsGroup->GetTargetIcon(7) : ObjectGuid();
    bool tankTargetRead = !skullGuid.IsEmpty();
    Player* assistedTank = nullptr;
    Unit* tankTarget = tankTargetRead ? GetGroupTankTarget(ai, &assistedTank) : nullptr;
    bool const skullDefers = tankTargetRead &&
        !(rti && PlayerChaseMarked(bot, rti) && (PlayerChaseLeader(ai, bot) || PlayerKillFirstBoss(ai, bot))) &&
        SkullDefersToTank(ai, dpsGroup, skullGuid, tankTarget, assistedTank);
    bool const rtiIsSkull = rti && !skullGuid.IsEmpty() && rti->GetGUID() == skullGuid;

    if (rti && !(rtiIsSkull && skullDefers) && !AttackersValue::IsKeepoutSetAside(rti, bot) && !HeldDpsTarget(ai, bot, rti) &&
        !(linked && LinkedDeathHoldsMember(linkedScan.param, linkedScan.members, TortoiseBots::guid::Key(rti->GetGUID()))))
        return pick(rti, rtiIsSkull ? targetchange::TargetPick::Skull : targetchange::TargetPick::Focus);

    if (Unit* fankriss = GetFankrissSpawnTarget(ai))
        return pick(fankriss, targetchange::TargetPick::FankrissSpawn);

    if (Unit* const runner = PlayerChaseReturnedRunner(ai, bot))
        return pick(runner, targetchange::TargetPick::Runner);

    GeneralDpsStrategy ccProbe(ai, 0.0f);

    if (Unit* const target = PlayerChaseRangedTarget(ai, bot))
        return pick(target, targetchange::TargetPick::Tournament);

    // A nearly dead mob running from the fight comes before the tank's victim:
    // left alone it fetches help or leaves an event wave unfinished.
    if (Unit* runner = FinishRunnerTarget(ai, bot, AI_VALUE(Unit*, "current target"), ccProbe))
        return pick(runner, targetchange::TargetPick::Runner);

    // A linked_death group (ai_boss_tactic kind linked_death, "die together") splits the free DPS bots' damage: the
    // pick is the member with the highest health fraction, never one at or below the row's param % while another is
    // above it, and it outranks the tank's victim, so the guard's pickups do not drag the raid onto one member (an
    // explicit order wins above; a raid mark wins unless it names a held member). Once every living member is at or
    // below param % the group is released: the release burn follows the row's burn order (all DPS on the first living
    // member, then the next), so the encounter's raiser chain dies in the order that keeps the window open. A group
    // with no order keeps the old released pick. While it is held with nothing above param % reachable, the bot waits
    // instead of turning on a held member.
    if (linked)
    {
        const int pickIndex = linkedHold ? PickLinkedDeath(linkedScan.param, linkedScan.members)
                                         : linkedScan.order.empty()
                                               ? -1
                                               : PickLinkedDeathBurn(linkedScan.order, linkedScan.members);
        if (pickIndex >= 0)
            return pick(linkedScan.units[pickIndex], targetchange::TargetPick::LinkedDeath);
        if (linkedHold)
            return nullptr; // a held group with no member above param % in reach: wait for the equalise
    }

    // A melee damage dealer whose own target cannot be reached or seen for more than about 5 s takes the enemy the tank
    // fights, but only when that enemy passes every filter below (CC/sheep, wasted, held/hold_kill incl. the fight tether,
    // runner, wakes-pack, linked-death hold); no filter is weakened. An idle-pack hold counts as stuck too (it has no time
    // limit, so this fires for it now). The clock is per bot AND target and resets on a fight end, target change, step or
    // wipe (fightKey). Explicit orders, the boss plan and player raid marks already returned above.
    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot) && !ai->IsRanged(bot))
    {
        Unit* const own = AI_VALUE(Unit*, "current target");
        Unit* const tankEnemy = GetGroupTankTarget(ai);
        ai::StandPullLeash leash;
        bool tankFighting = false;
        std::uint64_t tankTargetGuid = 0;
        bool const leashRead = TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTargetGuid);
        std::uint64_t fightKey = 0;
        TortoiseBots::run::RunClockOfMember(bot, fightKey);
        bool stuck = false;
        if (own && own->IsInWorld() && own->GetMapId() == bot->GetMapId() && own->IsAlive() &&
            !bot->IsWithinMeleeRange(own))
        {
            stuck = !bot->IsWithinLOSInMap(own) ||
                (own->IsCreature() && own->ToCreature()->CanNotReachTarget());
            if (!stuck && leashRead)
                stuck = ai::StandPullLeashHoldsTarget(ai, bot, own, sPlayerbotAIConfig.meleeDistance, true, leash,
                    tankFighting, tankTargetGuid);
        }
        std::uint32_t const nowMs = WorldTimer::getMSTime();
        if (!own || !stuck || !bot->IsInCombat())
        {
            stuckTarget = ObjectGuid();
            stuckSinceMs = 0;
            stuckFightKey = 0;
        }
        else if (stuckTarget != own->GetGUID() || stuckFightKey != fightKey)
        {
            stuckTarget = own->GetGUID();
            stuckFightKey = fightKey;
            stuckSinceMs = nowMs;
        }
        ai::MeleeTankFallbackFacts fallback;
        fallback.meleeDamageDealer = true;
        fallback.hasOwnTarget = own != nullptr;
        fallback.ownTargetStuck = stuck;
        fallback.tankTargetUsable = tankEnemy && tankEnemy->IsAlive() && tankEnemy->IsInWorld() &&
            tankEnemy->GetMapId() == bot->GetMapId();
        fallback.tankTargetAllowed = tankEnemy && !ccProbe.IsCcTarget(tankEnemy) &&
            !FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, tankEnemy) &&
            !IsWastedDpsTarget(ai, tankEnemy) && !HeldDpsTarget(ai, bot, tankEnemy) &&
            !RunnerNotPicked(ai, bot, tankEnemy) &&
            !KillWakesPack(ai, bot, tankEnemy) &&
            !(linked && LinkedDeathHoldsMember(linkedScan.param, linkedScan.members,
                                               TortoiseBots::guid::Key(tankEnemy->GetGUID())));
        fallback.tankTargetIsOwn = tankEnemy && own && tankEnemy == own;
        fallback.stuckMs = (stuck && own && stuckTarget == own->GetGUID() && stuckFightKey == fightKey && stuckSinceMs != 0)
            ? nowMs - stuckSinceMs : 0;
        if (ai::MeleeTakesTankTarget(fallback))
            return pick(tankEnemy, targetchange::TargetPick::Tank);
    }

    if (!tankTargetRead)
        tankTarget = GetGroupTankTarget(ai);
    if (!PlayerbotAI::IsTank(bot) && !PlayerbotAI::IsHeal(bot))
        if (Unit* const charmer = AttackersValue::PlayerLedEnemyCharmer(ai, bot);
            charmer && !ccProbe.IsCcTarget(charmer) && !HeldDpsTarget(ai, bot, charmer) &&
            !RunnerNotPicked(ai, bot, charmer) && !KillWakesPack(ai, bot, charmer))
            return pick(charmer, targetchange::TargetPick::Tournament);
    if (tankTarget)
    {
        if (!ccProbe.IsCcTarget(tankTarget) &&
            !FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, tankTarget) &&
            !IsWastedDpsTarget(ai, tankTarget) && !HeldDpsTarget(ai, bot, tankTarget) &&
            !RunnerNotPicked(ai, bot, tankTarget) &&
            !KillWakesPack(ai, bot, tankTarget) &&
            !(linked && LinkedDeathHoldsMember(linkedScan.param, linkedScan.members,
                                               TortoiseBots::guid::Key(tankTarget->GetGUID()))))
            return pick(tankTarget, skullDefers ? targetchange::TargetPick::SkullYields :
                                                  targetchange::TargetPick::Tank);
    }

    // mod-playerbots picks the tournament by bot type in groups of 4+
    // (DpsTargetValue.cpp:281-295); small groups always run the general pick.
    // Every tournament skips the CC marks; when they are all that is left,
    // the marked mob is killed last instead of never (FindLastCcTarget).
    Unit* target = PickTournament(!skullDefers);
    targetchange::TargetPick fallbackRule = targetchange::TargetPick::Tournament;
    if (!target)
    {
        target = FindLastCcTarget();
        fallbackRule = targetchange::TargetPick::LastCc;
        // The last-CC fallback is a pick like the others: a melee bot does not walk to it through an idle pack.
        if (target && KillWakesPack(ai, bot, target))
            target = nullptr;
    }
    // Nobody attacks a held entry: with nothing unheld left the value returns null and the bot waits for the blocker.
    // The same for a held linked_death member (a latch with no order, or a member above param % out of reach): the
    // bot stops instead of nuking it, which would start the raise the hold exists to prevent.
    if (HeldDpsTarget(ai, bot, target))
        return nullptr;
    if (linked && target &&
        LinkedDeathHoldsMember(linkedScan.param, linkedScan.members, TortoiseBots::guid::Key(target->GetGUID())))
        return nullptr;
    return pick(target, fallbackRule);
}

class FindMaxHpTargetStrategy : public FindNonCcTargetStrategy
{
public:
    FindMaxHpTargetStrategy(PlayerbotAI* ai) : FindNonCcTargetStrategy(ai)
    {
        maxHealth = 0;
    }

public:
    virtual void CheckAttacker(Unit* attacker, ThreatManager* threatManager) override
    {
        // Same CC-mark rule as every other picker: a protected mark is
        // skipped, a free one is a normal enemy. A held entry is nobody's pick: the hold_kill blocker is the kill.
        if (IsCcTarget(attacker) || FindNonCcTargetStrategy::SkipsCrowdControlledTarget(ai, attacker) ||
            HeldDpsTarget(ai, ai->GetBot(), attacker))
            return;
        if (!result || result->GetHealth() < attacker->GetHealth())
            result = attacker;
    }

protected:
    float maxHealth;
};

Unit* DpsAoeTargetValue::Calculate()
{
    // An opted-in Fankriss DPS: a raid healer's bug, then the raid's one
    // shared Spawn inside the formation, win even over an old boss order.
    // Tanks, healers and DPS without a Fankriss role never get these picks.
    if (Unit* target = GetFankrissDpsTarget(ai))
        return target;
    if (Unit* spawn = GetFankrissSpawnTarget(ai))
        if (spawn->GetEntry() == 15630)
            return spawn;

    if (Unit* planned = TortoiseBots::bossplan::PickKill(ai, bot).unit)
        return planned;

    // (No recursion: the non-pick falls through to the picks below, which never read the explicit target.)
    if (Unit* explicitTarget = GetExplicitAttackTarget())
        if (!OrderedOneAtATimeNonPick(ai, bot, explicitTarget))
        {
            Unit* const enemy = TankReachFollowEnemy(context, explicitTarget);
            return enemy ? enemy : explicitTarget;
        }

    if (Player* const guide = TortoiseBots::run::GuidePlayerOf(bot))
        return ai::GuidePick(ai, bot, guide);

    Unit* rti = RtiTargetValue::CalculateFocus();
    if (rti && !AttackersValue::IgnoresTrainingDummy(rti, bot) && !AttackersValue::IsKeepoutSetAside(rti, bot) && !HeldDpsTarget(ai, bot, rti) &&
        !PossibleAttackTargetsValue::LeftAsImmune(rti, bot)) return rti;

    FindMaxHpTargetStrategy strategy(ai);
    return TargetValue::FindTarget(&strategy);
}
