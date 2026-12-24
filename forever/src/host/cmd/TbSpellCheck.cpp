// #1277 per-spell floor check: see TbSpellCheck.h. The expected hit is the core's data with the caster's and target's stats, talents
// and auras through the core's modifier functions; the measured one comes from a real cast; the data itself is held to the reference.
#include "host/TbCoreGlue.h"
#include "host/cmd/TbSpellCheck.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbDashboardAutostartPure.h"
#include "host/TbSpellHelpers.h"
#include "host/data/TbSpellReference.gen.h"

#include "Chat.h"
#include "Config.h"
#include "Creature.h"
#include "DB2Stores.h"
#include "GitRevision.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SmartEnum.h"
#include "SpellHistory.h"
#include "SpellMgr.h"
#include "WorldSession.h"

#include <cmath>
#include <fstream>
#include <map>
#include <vector>

namespace TortoiseBots
{
namespace spellcheck
{
namespace
{
constexpr uint32 kGapMs = 500;              // between two casts: a missile or a proc of the last one has landed
constexpr uint32 kWaitMs = 10000;           // beyond a spell's own duration
constexpr float kRangedSpellYd = 25.0f;     // a spell with this range or more is cast from where the bot arrived
constexpr int kBaseSamples = 200;
constexpr uint32 kDataLevel = 60;           // the reference holds the base roll at this level
constexpr uint32 kProbe = 100000;           // large enough that the core's rounding does not matter

bool IsWeaponEffect(uint32 effect)
{
    return effect == SPELL_EFFECT_WEAPON_DAMAGE || effect == SPELL_EFFECT_WEAPON_DAMAGE_NOSCHOOL ||
        effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG || effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE;
}

bool IsDirectEffect(uint32 effect)
{
    return effect == SPELL_EFFECT_SCHOOL_DAMAGE || effect == SPELL_EFFECT_HEALTH_LEECH || IsWeaponEffect(effect);
}

bool IsTickEffect(SpellEffectInfo const& effect)
{
    return effect.Effect == SPELL_EFFECT_APPLY_AURA &&
        (effect.ApplyAuraName == SPELL_AURA_PERIODIC_DAMAGE || effect.ApplyAuraName == SPELL_AURA_PERIODIC_LEECH);
}

Facts FactsOf(SpellInfo const* info)
{
    Facts f;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        f.direct |= IsDirectEffect(effect.Effect);
        f.periodic |= IsTickEffect(effect);
        f.triggered |= effect.Effect == SPELL_EFFECT_TRIGGER_SPELL || effect.ApplyAuraName == SPELL_AURA_PERIODIC_TRIGGER_SPELL;
        f.groundArea |= effect.Effect == SPELL_EFFECT_PERSISTENT_AREA_AURA;
        f.pet |= effect.Effect && (effect.TargetA.GetTarget() == TARGET_UNIT_PET || effect.TargetB.GetTarget() == TARGET_UNIT_PET);
    }
    f.comboPoints = info->HasAttribute(SPELL_ATTR1_FINISHING_MOVE_DAMAGE) || info->HasAttribute(SPELL_ATTR1_FINISHING_MOVE_DURATION);
    f.stealth = info->HasAttribute(SPELL_ATTR0_ONLY_STEALTHED);
    return f;
}

// The core's own base roll (data, level, talents on the points), sampled. A spell-school hit rolls its whole amount later by the
// variance it hands out here; a physical one rolls the base itself.
Range BaseRoll(Player* bot, Creature* dummy, SpellInfo const* info, SpellEffectInfo const& effect)
{
    bool const rollsWhole = (effect.Effect == SPELL_EFFECT_SCHOOL_DAMAGE || effect.Effect == SPELL_EFFECT_HEALTH_LEECH) &&
        info->GetSchoolMask() != SPELL_SCHOOL_MASK_NORMAL;
    Range r{ 1e12, 0.0, -1e12 };
    double spread = 0.0;
    for (int i = 0; i < kBaseSamples; ++i)
    {
        float variance = 0.0f;
        double const value = double(effect.CalcValue(bot, nullptr, dummy, &variance));
        r.lo = std::min(r.lo, value);
        r.hi = std::max(r.hi, value);
        r.mean += value / kBaseSamples;
        spread = std::max(spread, double(std::fabs(variance)));
    }
    if (rollsWhole)
        r = Range{ r.mean * (1.0 - spread), r.mean, r.mean * (1.0 + spread) };
    return r;
}

char const* NameOf(SpellInfo const* info) { return TbSpellHelpers::SpellName(info); }

ClassicSpellValue::Value const* ClassicRow(SpellInfo const* info, SpellEffectInfo const& effect)
{
    uint32 const id = sSpellMgr->GetClassicValueSpellId(info->Id);
    return ClassicSpellValue::AppliesToSpell(id) ? sSpellMgr->GetClassicSpellValue(id, uint32(effect.EffectIndex)) : nullptr;
}

// The spell power factor the data gives an effect, with the low-level penalty, no talents.
double DataCoefficient(SpellInfo const* info, SpellEffectInfo const& effect)
{
    return ClassicSpellValue::BonusCoefficientWithLevelPenalty(ClassicRow(info, effect), effect.BonusCoefficient, int32(info->SpellLevel));
}

// The data's own numbers of each damage effect: no bot, no talents, so the same on every run of the same core.
std::vector<DataRow> DataRows(SpellInfo const* info)
{
    std::vector<DataRow> rows;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (!IsDirectEffect(effect.Effect) && !IsTickEffect(effect))
            continue;
        DataRow row;
        row.spell = info->Id;
        row.effect = uint32(effect.EffectIndex);
        row.rank = info->GetRank();
        row.name = NameOf(info);
        ClassicSpellValue::Value const* classic = ClassicRow(info, effect);
        int32 const from = int32(std::max(info->BaseLevel, info->SpellLevel));
        if (classic && ClassicSpellValue::MatchesEffect(*classic, effect.Effect, effect.ApplyAuraName, effect.MiscValue))
        {
            double const mean = ClassicSpellValue::ValueAtLevel(*classic, kDataLevel, from, info->MaxLevel);
            double const half = classic->DieSides > 1 ? (classic->DieSides - 1) / 2.0 : 0.0;
            row.lo = mean - half;
            row.hi = mean + half;
        }
        else
        {
            int32 const level = int32(info->MaxLevel ? std::min(kDataLevel, info->MaxLevel) : kDataLevel);
            double const mean = effect.BasePoints + effect.RealPointsPerLevel * std::max(level - from, 0);
            double const half = std::fabs(mean * effect.Scaling.Variance) / 2.0;
            row.lo = mean - half;
            row.hi = mean + half;
        }
        row.coeff = DataCoefficient(info, effect);
        row.apCoeff = effect.BonusCoefficientFromAP;
        row.school = uint32(info->GetSchoolMask());
        row.castMs = info->CalcCastTime();
        row.core = std::string(GitRevision::GetHash()).substr(0, 10);
        rows.push_back(row);
    }
    return rows;
}

Reference const& TheReference()
{
    static Reference const reference = []
    {
        Reference out;
        for (char const* row : kReferenceRows)
            AddRow(out, row);
        return out;
    }();
    return reference;
}

// One effect with the data's coefficient: (base + power x coefficient + attack power x its own) x percent done, then the flat and
// percent spell modifiers of the bot's talents and the target's damage taken auras. `bonusPart` gets the coefficient's share.
Range DataDamage(Player* bot, Creature* dummy, SpellInfo const* info, SpellEffectInfo const& effect, DamageEffectType type,
    SpellResult& result, double& bonusPart)
{
    Range const base = BaseRoll(bot, dummy, info, effect);
    Bonus bonus;
    if (!info->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS))
    {
        auto const talented = [bot, info](double coefficient)
        {
            float scaled = float(coefficient) * 100.0f;
            bot->ApplySpellMod(info, SpellModOp::BonusCoefficient, scaled);
            return double(scaled) / 100.0;
        };
        double const data = DataCoefficient(info, effect);
        bonus.coeff = talented(data);
        bonus.power = bot->SpellBaseDamageBonusDone(info->GetSchoolMask()) + bot->GetClassicSpellDamageVersus(dummy->GetCreatureTypeMask());
        if (effect.BonusCoefficientFromAP > 0.0f)
        {
            bonus.apCoeff = talented(effect.BonusCoefficientFromAP);
            bonus.ap = bot->GetTotalAttackPowerValue(info->IsRangedWeaponSpell() && info->DmgClass != SPELL_DAMAGE_CLASS_MELEE
                ? RANGED_ATTACK : BASE_ATTACK);
        }
        bonus.pct = bot->SpellDamagePctDone(dummy, info, type, effect);
        result.coeff = std::max({ result.coeff, data, double(effect.BonusCoefficientFromAP) });
        result.power = data > 0.0 ? bonus.power : bonus.ap;
    }

    double const taken = dummy->SpellDamageBonusTaken(bot, info, kProbe, type) / double(kProbe);
    Range r = WithBonus(base, bonus);
    for (double* value : { &r.lo, &r.mean, &r.hi })
    {
        float modded = float(*value);
        bot->ApplySpellMod(info, type == DOT ? SpellModOp::PeriodicHealingAndDamage : SpellModOp::HealingAndDamage, modded);
        *value = modded * taken;
    }
    double const flat = bonus.coeff * bonus.power + bonus.apCoeff * bonus.ap;
    bonusPart += base.mean + flat > 0.0 ? r.mean * flat / (base.mean + flat) : 0.0;
    return r;
}

// What a weapon spell must at least be built from: weapon damage and the spell's flat part, times its percent. Held to half.
Range WeaponHit(Player* bot, Creature* dummy, SpellInfo const* info)
{
    double flat = 0.0, percent = 1.0;
    bool normalized = false;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (!IsWeaponEffect(effect.Effect))
            continue;
        if (effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
            percent *= BaseRoll(bot, dummy, info, effect).mean / 100.0;
        else
            flat += BaseRoll(bot, dummy, info, effect).mean;
        normalized |= effect.Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG;
    }
    float lo = 0.0f, hi = 0.0f;
    static_cast<Unit*>(bot)->CalculateMinMaxDamage(info->GetAttackType(), normalized,
        (info->GetSchoolMask() & SPELL_SCHOOL_MASK_NORMAL) != 0, lo, hi);
    return Scale(Range{ lo + flat, (double(lo) + hi) / 2.0 + flat, hi + flat }, percent);
}

// What the target takes off a hit (armor, level scaling), as a factor.
double TargetFactor(Player* bot, Creature* dummy, SpellInfo const* info)
{
    double factor = 1.0 / std::max(dummy->GetHealthMultiplierForTarget(bot), 0.01f);
    if (Unit::IsDamageReducedByArmor(info->GetSchoolMask(), info))
        factor *= double(Unit::CalcArmorReducedDamage(bot, dummy, kProbe, info, info->GetAttackType())) / kProbe;
    return factor * sSpellMgr->GetClassicVersusFactor(info->Id, ClassicVersusBonus::Kind::Damage, dummy);
}

// The expectation as things stand right now (procs come and go), averaged over the casts.
void Expect(Player* bot, Creature* dummy, SpellInfo const* info, SpellResult& r, uint32 sample)
{
    Range hit, tick;
    double hitBonus = 0.0, tickBonus = 0.0;
    uint32 period = 0;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (IsWeaponEffect(effect.Effect))
            r.floor = true;
        else if (IsDirectEffect(effect.Effect))
            hit = Add(hit, DataDamage(bot, dummy, info, effect, SPELL_DIRECT_DAMAGE, r, hitBonus));
        else if (IsTickEffect(effect) && effect.ApplyAuraPeriod)
        {
            period = effect.ApplyAuraPeriod;
            tick = Add(tick, DataDamage(bot, dummy, info, effect, DOT, r, tickBonus));
        }
    }
    if (r.floor)
        hit = Add(hit, WeaponHit(bot, dummy, info));

    // Binary spells and physical damage have no partial resist; a tick rolls a share of it only.
    r.resist = (info->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) && !info->HasAttribute(SPELL_ATTR0_CU_BINARY_SPELL)
        ? Unit::CalculateAverageResistReduction(bot, info->GetSchoolMask(), dummy, info) : 0.0;
    r.tickShare = Unit::ClassicTickResistShare(info, true);
    double const armor = TargetFactor(bot, dummy, info);
    double const direct = armor * (1.0 - r.resist), periodic = armor * (1.0 - r.resist * r.tickShare);
    double const old = double(sample), now = 1.0 / (old + 1.0);
    r.hit = Scale(Add(Scale(r.hit, old), Scale(hit, direct)), now);
    r.tick = Scale(Add(Scale(r.tick, old), Scale(tick, periodic)), now);
    r.hitBonus = (r.hitBonus * old + hitBonus * direct) * now;
    r.tickBonus = (r.tickBonus * old + tickBonus * periodic) * now;
    r.critMult = double(Unit::SpellCriticalDamageBonus(bot, info, kProbe, dummy)) / kProbe;      // of a tick
    r.ticks = period ? uint32(std::max(info->CalcDuration(bot), 0)) / period +
        (info->HasAttribute(SPELL_ATTR5_EXTRA_INITIAL_PERIOD) ? 1u : 0u) : 0u;
}

// The highest rank of each name the bot knows that `args` asks for; without a spell named, its class's damage spells.
std::vector<SpellInfo const*> Pick(Player* bot, Args const& args)
{
    std::map<std::string, SpellInfo const*> picked;
    ChrClassesEntry const* own = sChrClassesStore.LookupEntry(bot->GetClass());
    uint32 wantedId = 0;
    bool const byId = ParseNumber(args.spell, wantedId);
    for (auto const& entry : bot->GetSpellMap())
    {
        if (entry.second.state == PLAYERSPELL_REMOVED || entry.second.disabled)
            continue;
        SpellInfo const* info = sSpellMgr->GetSpellInfo(entry.first, DIFFICULTY_NONE);
        if (!info || info->IsPassive())
            continue;
        std::string const name = Lower(NameOf(info));
        if (args.spell.empty())
        {
            Facts const f = FactsOf(info);
            if (!own || info->SpellFamilyName != own->SpellClassSet || !(f.direct || f.periodic || f.triggered || f.groundArea))
                continue;
        }
        else if (byId ? info->Id != wantedId : name != args.spell)
            continue;
        SpellInfo const*& best = picked[name];
        if (!best || info->SpellLevel > best->SpellLevel || (info->SpellLevel == best->SpellLevel && info->Id > best->Id))
            best = info;
    }
    std::vector<SpellInfo const*> out;
    for (auto const& spell : picked)
        out.push_back(spell.second);
    return out;
}
} // namespace

struct Session
{
    std::string botName;
    ObjectGuid requester;
    uint32 casts = kDefaultCasts;
    std::vector<SpellInfo const*> spells;
    std::size_t next = 0;
    uint32 pass = 0, fail = 0, skip = 0;

    bool arrived = false;
    Position home;                          // where the bot stood when the dummy rose: the ranged spot

    SpellInfo const* info = nullptr;        // the spell being measured
    SpellResult result;
    std::string warning;
    uint32 wanted = 0, attempts = 0, landed = 0;
    bool waiting = false;
    uint32 waitMs = 0;
    bool held = false;                      // the dummy was in combat at the last look
    bool hitRolled = false;                 // the next damage is the direct hit, not a tick
    bool crit = false;                      // and it was a crit
    Attempt attempt;
};

namespace
{
void Report(Session const& s, std::string const& line)
{
    TC_LOG_INFO("tortoisebots", "{}", line);
    if (!s.requester.IsEmpty())
        if (Player* gm = ObjectAccessor::FindPlayer(s.requester); gm && gm->GetSession())
            ChatHandler(gm->GetSession()).SendSysMessage(line);
}

void Finish(Session& s)
{
    std::string why;
    Verdict const verdict = Judge(s.result, why);
    ++(verdict == Verdict::Pass ? s.pass : verdict == Verdict::Fail ? s.fail : s.skip);
    Report(s, ResultLine(s.botName, s.info->Id, NameOf(s.info), s.result) + s.warning);
    s.info = nullptr;
}

void Skip(Session& s, SpellInfo const* info, std::string const& reason)
{
    ++s.skip;
    Report(s, SkipLine(s.botName, info->Id, NameOf(info), reason));
    s.info = nullptr;
}

bool Held(Creature* dummy) { return dummy->IsInCombat() && !dummy->IsInEvadeMode(); }

// The next spell: its data against the reference first, then how many casts a judgement takes.
void Next(Session& s, Player* bot, Creature* dummy)
{
    SpellInfo const* info = s.spells[s.next++];
    Facts const facts = FactsOf(info);
    if (char const* reason = SkipReason(facts))
        return Skip(s, info, reason);
    std::vector<DataRow> const rows = DataRows(info);
    std::string diff;
    DataState const state = CheckData(rows, TheReference(), diff);
    if (state != DataState::Same)
    {
        ++(state == DataState::Differs ? s.fail : s.skip);
        return Report(s, DataLine(s.botName, info->Id, NameOf(info), state, diff));
    }
    if (dummy->IsImmunedToDamage(bot, info))
        return Skip(s, info, "immune");

    s.result = SpellResult{};
    s.result.direct = facts.direct;
    s.result.dot = facts.periodic;
    Expect(bot, dummy, info, s.result, 0);
    s.wanted = CastsWanted(s.result, s.casts);
    if (!s.wanted)
        return Skip(s, info, "not-enough-spell-power-to-judge");
    // A plain direct nuke: one damage effect, a school, a cast time.
    s.warning = facts.direct && !facts.periodic && !s.result.floor && rows.size() == 1 && info->GetSchoolMask() != SPELL_SCHOOL_MASK_NORMAL
        ? CastTimeWarning(rows[0].coeff, rows[0].castMs, ClassicSpellValue::LevelPenalty(int32(info->SpellLevel))) : std::string();
    s.info = info;
    s.attempts = s.landed = 0;
    s.waiting = false;
    s.waitMs = 0;
}

// Cooldowns, resources, a clean dummy, and the spot the spell is cast from: behind the dummy in melee, or the arrival spot.
void Prepare(Session& s, Player* bot, Creature* dummy)
{
    ObjectGuid const botGuid = bot->GetGUID();
    dummy->RemoveAppliedAuras([botGuid](AuraApplication const* aura) { return aura->GetBase()->GetCasterGUID() == botGuid; });
    bot->InterruptNonMeleeSpells(false);
    bot->GetSpellHistory()->ResetAllCooldowns();
    bot->GetSpellHistory()->CancelGlobalCooldown(s.info);
    for (Powers power : { POWER_MANA, POWER_RAGE, POWER_FOCUS, POWER_ENERGY })
        bot->SetFullPower(power);

    bool const ranged = s.info->GetMaxRange(false) >= kRangedSpellYd;
    Position spot = s.home;
    if (!ranged)
    {
        float const reach = bot->GetCombatReach() + dummy->GetCombatReach();
        float const behind = dummy->GetOrientation() + float(M_PI);
        spot.Relocate(dummy->GetPositionX() + reach * std::cos(behind), dummy->GetPositionY() + reach * std::sin(behind),
            dummy->GetPositionZ());
    }
    bot->StopMoving();
    bot->GetMotionMaster()->Clear();
    bot->SetStandState(UNIT_STAND_STATE_STAND);
    bot->UpdatePosition(spot.GetPositionX(), spot.GetPositionY(), spot.GetPositionZ(),
        std::atan2(dummy->GetPositionY() - spot.GetPositionY(), dummy->GetPositionX() - spot.GetPositionX()), true);
    bot->SetSelection(dummy->GetGUID());
    bot->Attack(dummy, !ranged);            // on-next-swing spells land with the swing
}

void Cast(Session& s, Player* bot, Creature* dummy)
{
    Prepare(s, bot, dummy);
    Expect(bot, dummy, s.info, s.result, s.result.casts);
    s.attempt = Attempt{};
    s.hitRolled = s.crit = false;
    s.held = Held(dummy);
    s.waitMs = 0;
    s.waiting = true;                       // an instant spell rolls and lands inside the call
    SpellCastResult const res = bot->CastSpell(dummy, s.info->Id);
    if (res == SPELL_CAST_OK)
    {
        ++s.result.casts;
        ++s.attempts;
        return;
    }
    s.waiting = false;
    if (!s.result.casts)
        Skip(s, s.info, res == SPELL_FAILED_NO_POWER ? std::string("resource-never-enough")
            : std::string("cast-refused:") + EnumUtils::ToConstant(res));
    else if (++s.attempts >= s.wanted * 3)
        Finish(s);
}

// The cast is over: the hit or the miss is in, and damage over time has run out.
void Collect(Session& s, Player* bot, Creature* dummy)
{
    Attempt const& a = s.attempt;
    bool const over = s.waitMs >= kWaitMs + uint32(std::max(s.info->GetMaxDuration(), 0));
    bool const missedOnly = a.missed && !a.hit && !a.crit;
    bool const hitIn = !s.result.direct || a.hit || a.crit;
    bool const dotOut = !s.result.dot || (!dummy->HasAura(s.info->Id, bot->GetGUID()) && (a.application > 0.0 || s.waitMs >= 3000));
    if (!over && (bot->IsNonMeleeSpellCast(false) || !(missedOnly || (hitIn && dotOut))))
        return;
    s.waiting = false;
    s.waitMs = 0;
    if (Record(s.result, a))
        ++s.landed;
    if (s.landed >= s.wanted || s.attempts >= s.wanted * 3)
        Finish(s);
}
} // namespace

std::shared_ptr<Session> Open(Player* bot, Args const& args, ObjectGuid requester)
{
    std::vector<SpellInfo const*> spells = Pick(bot, args);
    if (spells.empty())
        return nullptr;
    auto session = std::make_shared<Session>();
    session->botName = bot->GetName();
    session->requester = requester;
    session->casts = args.casts;
    session->spells = std::move(spells);
    return session;
}

std::string Export(Player* bot, Args const& args)
{
    std::string const path = dashboard_autostart::EffectiveLogsDir(sConfigMgr->GetStringDefault("LogsDir", "")) +
        "/spell-reference-" + std::to_string(bot->GetClass()) + ".tsv";
    std::ofstream file(path);
    uint32 rows = 0;
    for (SpellInfo const* info : Pick(bot, args))
        if (!SkipReason(FactsOf(info)))
            for (DataRow const& row : DataRows(info))
            {
                std::string const line = FormatRow(row);
                TC_LOG_INFO("tortoisebots", "[SPELLREF] {}", line);
                file << line << '\n';
                ++rows;
            }
    return "spellcheck export rows=" + std::to_string(rows) + " file=" + (file ? path : std::string("failed,see-[SPELLREF]-log-lines"));
}

bool Step(Session& s, Player* bot, Creature* dummy, uint32 diff)
{
    if (!s.arrived)
    {
        s.arrived = true;
        s.home = bot->GetPosition();
    }
    s.waitMs += diff;
    bool const held = Held(dummy);
    if (s.waiting && (dummy->IsInEvadeMode() || (s.held && !held)))
        s.attempt.reset = true;             // a reset takes the debuffs off the dummy
    s.held = held;
    if (s.info)
    {
        if (s.waiting)
            Collect(s, bot, dummy);
        else if (s.waitMs >= kGapMs)
            Cast(s, bot, dummy);
        return false;
    }
    if (s.next >= s.spells.size())
        return true;
    Next(s, bot, dummy);
    return false;
}

void OnHit(Session& s, uint32 spellId, uint8 outcome)
{
    if (!s.info || !s.waiting || s.info->Id != spellId)
        return;
    if (outcome == HIT_OUTCOME_MISS || outcome == HIT_OUTCOME_DODGE || outcome == HIT_OUTCOME_PARRY || outcome == HIT_OUTCOME_RESIST)
        s.attempt.missed = true;
    else
    {
        s.hitRolled = true;
        s.crit = outcome == HIT_OUTCOME_CRIT;
    }
}

void OnDamage(Session& s, uint32 spellId, uint32 damage)
{
    if (!s.info || !s.waiting || s.info->Id != spellId || !damage)
        return;
    if (s.result.direct && (s.hitRolled || !s.result.dot))
    {
        if (s.hitRolled && s.crit)
            s.attempt.crit = true;          // the average is judged on the other hits
        else
        {
            s.result.hits.Add(damage);
            s.attempt.hit = true;
        }
        s.hitRolled = false;
    }
    else
        s.attempt.application += NormalTick(damage, s.result);
}

void Close(Session& s, char const* ended)
{
    uint32 const done = s.pass + s.fail + s.skip;
    Report(s, "[SPELLCHECK] done bot=" + s.botName + " pass=" + std::to_string(s.pass) + " fail=" + std::to_string(s.fail) +
        " skip=" + std::to_string(s.skip) + " untested=" + std::to_string(s.spells.size() - std::min<std::size_t>(s.spells.size(), done)) +
        " ended=" + ended);
}
} // namespace spellcheck
} // namespace TortoiseBots

#endif
