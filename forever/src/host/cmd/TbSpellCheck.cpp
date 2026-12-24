// #1277 per-spell floor check: see TbSpellCheck.h. The expected number is built from the spell's own data (base roll, coefficient) and
// the caster's and target's stats, talents and auras through the core's modifier functions; the measured one comes from a real cast.
#include "host/TbCoreGlue.h"
#include "host/cmd/TbSpellCheck.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/TbSpellHelpers.h"

#include "Chat.h"
#include "Creature.h"
#include "Log.h"
#include "MotionMaster.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "SmartEnum.h"
#include "SpellHistory.h"
#include "SpellMgr.h"
#include "WorldSession.h"

#include <cmath>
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

uint32 FamilyOfClass(uint32 classId)
{
    switch (classId)
    {
        case CLASS_WARRIOR: return SPELLFAMILY_WARRIOR;
        case CLASS_PALADIN: return SPELLFAMILY_PALADIN;
        case CLASS_HUNTER:  return SPELLFAMILY_HUNTER;
        case CLASS_ROGUE:   return SPELLFAMILY_ROGUE;
        case CLASS_PRIEST:  return SPELLFAMILY_PRIEST;
        case CLASS_SHAMAN:  return SPELLFAMILY_SHAMAN;
        case CLASS_MAGE:    return SPELLFAMILY_MAGE;
        case CLASS_WARLOCK: return SPELLFAMILY_WARLOCK;
        case CLASS_DRUID:   return SPELLFAMILY_DRUID;
        default:            return SPELLFAMILY_GENERIC;
    }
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

// One effect with the data's coefficient: (base + power x coefficient + attack power x its own) x percent done, then the flat and
// percent spell modifiers of the bot's talents.
Range DataDamage(Player* bot, Creature* dummy, SpellInfo const* info, SpellEffectInfo const& effect, DamageEffectType type,
    SpellResult& result)
{
    Range const base = BaseRoll(bot, dummy, info, effect);
    if (info->HasAttribute(SPELL_ATTR3_IGNORE_CASTER_MODIFIERS))
        return base;

    uint32 const rowId = sSpellMgr->GetClassicValueSpellId(info->Id);
    ClassicSpellValue::Value const* row = ClassicSpellValue::AppliesToSpell(rowId)
        ? sSpellMgr->GetClassicSpellValue(rowId, uint32(effect.EffectIndex)) : nullptr;
    auto const talented = [bot, info](float coefficient)
    {
        float scaled = coefficient * 100.0f;
        bot->ApplySpellMod(info, SpellModOp::BonusCoefficient, scaled);
        return scaled / 100.0f;
    };

    Bonus bonus;
    bonus.coeff = talented(ClassicSpellValue::BonusCoefficientWithLevelPenalty(row, effect.BonusCoefficient, int32(info->SpellLevel)));
    bonus.power = bot->SpellBaseDamageBonusDone(info->GetSchoolMask()) + bot->GetClassicSpellDamageVersus(dummy->GetCreatureTypeMask());
    if (effect.BonusCoefficientFromAP > 0.0f)
    {
        bonus.apCoeff = talented(effect.BonusCoefficientFromAP);
        bonus.ap = bot->GetTotalAttackPowerValue(info->IsRangedWeaponSpell() && info->DmgClass != SPELL_DAMAGE_CLASS_MELEE
            ? RANGED_ATTACK : BASE_ATTACK);
    }
    bonus.pct = bot->SpellDamagePctDone(dummy, info, type, effect);
    result.coeff = bonus.coeff;
    result.power = bonus.power;

    Range r = WithBonus(base, bonus);
    for (double* value : { &r.lo, &r.mean, &r.hi })
    {
        float modded = float(*value);
        bot->ApplySpellMod(info, type == DOT ? SpellModOp::PeriodicHealingAndDamage : SpellModOp::HealingAndDamage, modded);
        *value = modded;
    }
    return r;
}

// Weapon damage plus the spell's flat and percent parts, in the order Spell::EffectWeaponDmg adds them.
Range WeaponHit(Player* bot, Creature* dummy, SpellInfo const* info)
{
    bool normalized = false;
    double fixed = 0.0;
    double percent = 1.0;
    SpellEffectInfo const* last = nullptr;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (!IsWeaponEffect(effect.Effect))
            continue;
        last = &effect;
        double const value = BaseRoll(bot, dummy, info, effect).mean;
        if (effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
            percent *= value / 100.0;
        else
            fixed += value;
        normalized |= effect.Effect == SPELL_EFFECT_NORMALIZED_WEAPON_DMG;
    }
    if (!last)
        return Range{};

    WeaponAttackType const attack = info->GetAttackType();
    bool const addPct = !info->HasAttribute(SPELL_ATTR6_IGNORE_CASTER_DAMAGE_MODIFIERS) &&
        (info->GetSchoolMask() & SPELL_SCHOOL_MASK_NORMAL);
    if (addPct)
        fixed *= bot->GetPctModifierValue(attack == RANGED_ATTACK ? UNIT_MOD_DAMAGE_RANGED
            : attack == OFF_ATTACK ? UNIT_MOD_DAMAGE_OFFHAND : UNIT_MOD_DAMAGE_MAINHAND, TOTAL_PCT);
    float lo = 0.0f, hi = 0.0f;
    static_cast<Unit*>(bot)->CalculateMinMaxDamage(attack, normalized, addPct, lo, hi);

    Range r{ lo, (double(lo) + hi) / 2.0, hi };
    for (double* value : { &r.lo, &r.mean, &r.hi })
    {
        for (SpellEffectInfo const& effect : info->GetEffects())
        {
            if (effect.Effect == SPELL_EFFECT_WEAPON_PERCENT_DAMAGE)
                *value *= percent;
            else if (IsWeaponEffect(effect.Effect))
                *value += fixed;
        }
        int32 const done = bot->MeleeDamageBonusDone(dummy, int32(std::lround(*value)), attack, SPELL_DIRECT_DAMAGE, info, last,
            MECHANIC_NONE, info->GetSchoolMask());
        *value = dummy->MeleeDamageBonusTaken(bot, done, attack, SPELL_DIRECT_DAMAGE, info);
    }
    return r;
}

// What the target takes off a hit (armor, level scaling) or adds to it (damage taken auras), as a factor.
double TargetFactor(Player* bot, Creature* dummy, SpellInfo const* info)
{
    double factor = 1.0 / std::max(dummy->GetHealthMultiplierForTarget(bot), 0.01f);
    if (Unit::IsDamageReducedByArmor(info->GetSchoolMask(), info))
        factor *= double(Unit::CalcArmorReducedDamage(bot, dummy, kProbe, info, info->GetAttackType())) / kProbe;
    return factor * sSpellMgr->GetClassicVersusFactor(info->Id, ClassicVersusBonus::Kind::Damage, dummy);
}

double CritMultiplier(Player* bot, Creature* dummy, SpellInfo const* info)
{
    if (info->DmgClass != SPELL_DAMAGE_CLASS_MELEE && info->DmgClass != SPELL_DAMAGE_CLASS_RANGED)
        return double(Unit::SpellCriticalDamageBonus(bot, info, kProbe, dummy)) / kProbe;
    uint32 bonus = kProbe;                  // a melee or ranged crit doubles; talents raise the bonus (Unit::CalculateSpellDamageTaken)
    bot->ApplySpellMod(info, SpellModOp::CritDamageAndHealing, bonus);
    double const pct = (bot->GetTotalAuraMultiplierByMiscMask(SPELL_AURA_MOD_CRIT_DAMAGE_BONUS, info->GetSchoolMask()) - 1.0f) * 100.0
        + bot->GetTotalAuraModifierByMiscMask(SPELL_AURA_MOD_CRIT_DAMAGE_PCT_VERSUS, dummy->GetCreatureTypeMask());
    return double(kProbe + bonus) / kProbe * (1.0 + pct / 100.0);
}

// The expectation as things stand right now (procs come and go), averaged over the casts.
void Expect(Player* bot, Creature* dummy, SpellInfo const* info, SpellResult& r, uint32 sample)
{
    Range hit, tick;
    uint32 period = 0;
    bool weapon = false;
    for (SpellEffectInfo const& effect : info->GetEffects())
    {
        if (IsWeaponEffect(effect.Effect))
            weapon = true;
        else if (IsDirectEffect(effect.Effect))
            hit = Add(hit, Scale(DataDamage(bot, dummy, info, effect, SPELL_DIRECT_DAMAGE, r),
                dummy->SpellDamageBonusTaken(bot, info, kProbe, SPELL_DIRECT_DAMAGE) / double(kProbe)));
        else if (IsTickEffect(effect) && effect.ApplyAuraPeriod)
        {
            period = effect.ApplyAuraPeriod;
            tick = Add(tick, Scale(DataDamage(bot, dummy, info, effect, DOT, r),
                dummy->SpellDamageBonusTaken(bot, info, kProbe, DOT) / double(kProbe)));
        }
    }
    if (weapon)
        hit = Add(hit, WeaponHit(bot, dummy, info));

    // Binary spells and physical damage have no partial resist; a tick rolls a share of it only.
    r.resist = (info->GetSchoolMask() & SPELL_SCHOOL_MASK_MAGIC) && !info->HasAttribute(SPELL_ATTR0_CU_BINARY_SPELL)
        ? Unit::CalculateAverageResistReduction(bot, info->GetSchoolMask(), dummy, info) : 0.0;
    double const factor = TargetFactor(bot, dummy, info);
    hit = Scale(hit, factor * (1.0 - r.resist));
    tick = Scale(tick, factor * (1.0 - r.resist / 2.0));
    double const old = double(sample), now = 1.0 / (old + 1.0);
    r.hit = Scale(Add(Scale(r.hit, old), hit), now);
    r.tick = Scale(Add(Scale(r.tick, old), tick), now);
    r.critMult = CritMultiplier(bot, dummy, info);
    r.ticks = period ? uint32(std::max(info->CalcDuration(bot), 0)) / period : 0;
}
} // namespace

struct Session
{
    std::string botName;
    ObjectGuid requester;
    uint32 casts = kDefaultCasts;
    std::vector<uint32> spells;
    std::size_t next = 0;
    uint32 pass = 0, fail = 0, skip = 0;

    bool arrived = false;
    Position home;                          // where the bot stood when the dummy rose: the ranged spot

    SpellInfo const* info = nullptr;        // the spell being measured
    SpellResult result;
    uint32 attempts = 0;
    uint32 landed = 0;
    bool waiting = false;
    uint32 waitMs = 0;
    bool hitRolled = false;                 // the next damage is the direct hit, not a tick
    bool crit = false;
    bool hit = false;
    bool missed = false;
    double application = 0.0;               // this cast's tick damage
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

char const* NameOf(SpellInfo const* info) { return TbSpellHelpers::SpellName(info); }

void Finish(Session& s)
{
    std::string why;
    Verdict const verdict = Judge(s.result, why);
    ++(verdict == Verdict::Pass ? s.pass : verdict == Verdict::Fail ? s.fail : s.skip);
    Report(s, ResultLine(s.botName, s.info->Id, NameOf(s.info), s.result));
    s.info = nullptr;
}

void Skip(Session& s, SpellInfo const* info, std::string const& reason)
{
    ++s.skip;
    Report(s, SkipLine(s.botName, info->Id, NameOf(info), reason));
    s.info = nullptr;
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
    s.hitRolled = s.crit = s.hit = s.missed = false;
    s.application = 0.0;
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
    else if (++s.attempts >= s.casts * 3)
        Finish(s);
}

// The cast is over: the hit or the miss is in, and damage over time has run out.
void Collect(Session& s, Player* bot, Creature* dummy)
{
    bool const over = s.waitMs >= kWaitMs + uint32(std::max(s.info->GetMaxDuration(), 0));
    bool const missedOnly = s.missed && !s.hit;
    bool const hitIn = !s.result.direct || s.hit;
    bool const dotOut = !s.result.dot || (!dummy->HasAura(s.info->Id, bot->GetGUID()) && (s.application > 0.0 || s.waitMs >= 3000));
    if (!over && (bot->IsNonMeleeSpellCast(false) || !(missedOnly || (hitIn && dotOut))))
        return;
    s.waiting = false;
    s.waitMs = 0;
    if (missedOnly)
        ++s.result.misses;
    else if (s.hit || s.application > 0.0)
        ++s.landed;
    if (s.application > 0.0)
        s.result.applications.Add(s.application, false);
    uint32 const wanted = s.result.direct ? s.casts : std::min(s.casts, kDotCasts);
    if (s.landed >= wanted || s.attempts >= wanted * 3)
        Finish(s);
}
} // namespace

std::shared_ptr<Session> Open(Player* bot, Args const& args, ObjectGuid requester)
{
    // The highest rank of each name. Without a spell named: the class's own spells that deal damage.
    std::map<std::string, SpellInfo const*> picked;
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
            if (info->SpellFamilyName != FamilyOfClass(bot->GetClass()) || !(f.direct || f.periodic || f.triggered || f.groundArea))
                continue;
        }
        else if (byId ? info->Id != wantedId : name != args.spell)
            continue;
        SpellInfo const*& best = picked[name];
        if (!best || info->SpellLevel > best->SpellLevel || (info->SpellLevel == best->SpellLevel && info->Id > best->Id))
            best = info;
    }
    if (picked.empty())
        return nullptr;

    auto session = std::make_shared<Session>();
    session->botName = bot->GetName();
    session->requester = requester;
    session->casts = args.casts;
    for (auto const& spell : picked)
        session->spells.push_back(spell.second->Id);
    return session;
}

bool Step(Session& s, Player* bot, Creature* dummy, uint32 diff)
{
    if (!s.arrived)
    {
        s.arrived = true;
        s.home = bot->GetPosition();
    }
    s.waitMs += diff;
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
    SpellInfo const* info = sSpellMgr->GetSpellInfo(s.spells[s.next++], DIFFICULTY_NONE);
    if (!info)
        return false;
    Facts const facts = FactsOf(info);
    if (char const* reason = SkipReason(facts))
    {
        Skip(s, info, reason);
        return false;
    }
    s.info = info;
    s.result = SpellResult{};
    s.result.direct = facts.direct;
    s.result.dot = facts.periodic;
    s.attempts = s.landed = 0;
    s.waiting = false;
    s.waitMs = 0;
    return false;
}

void OnHit(Session& s, uint32 spellId, uint8 outcome)
{
    if (!s.info || !s.waiting || s.info->Id != spellId)
        return;
    if (outcome == HIT_OUTCOME_MISS || outcome == HIT_OUTCOME_DODGE || outcome == HIT_OUTCOME_PARRY || outcome == HIT_OUTCOME_RESIST)
        s.missed = true;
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
        s.result.hits.Add(damage, s.hitRolled && s.crit);
        s.hit = true;
        s.hitRolled = false;
    }
    else
        s.application += NormalTick(damage, s.result);
}

void Close(Session& s)
{
    Report(s, "[SPELLCHECK] done bot=" + s.botName + " pass=" + std::to_string(s.pass) + " fail=" + std::to_string(s.fail) +
        " skip=" + std::to_string(s.skip) + " untested=" + std::to_string(s.spells.size() - std::min<std::size_t>(s.spells.size(),
        s.pass + s.fail + s.skip)));
}
} // namespace spellcheck
} // namespace TortoiseBots

#endif
