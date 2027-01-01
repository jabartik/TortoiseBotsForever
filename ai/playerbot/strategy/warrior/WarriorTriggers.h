#pragma once
#include "ItemTemplate.h"
#include "playerbot/strategy/triggers/GenericTriggers.h"
#include "playerbot/BattleShoutPolicy.h"
#include "playerbot/WarriorRageGatePolicy.h"
#include "WarriorGapCloser.h"

namespace ai
{
    // Sweeping Strikes is up and a protected enemy (a sheeped mob, a held CC mark,
    // a CC mark whose CC bot is ready) stands in its reach: the next swing would
    // copy onto it (CcCancelSwingSplashBuff).
    class SweepingStrikesNearCcTrigger : public Trigger
    {
    public:
        SweepingStrikesNearCcTrigger(PlayerbotAI* ai) : Trigger(ai, "sweeping strikes near cc") {}
        bool IsActive() override;
    };

    BUFF_TRIGGER_A(BattleStanceTrigger, "battle stance");
    BUFF_TRIGGER_A(DefensiveStanceTrigger, "defensive stance");
    BUFF_TRIGGER_A(BerserkerStanceTrigger, "berserker stance");
    BUFF_TRIGGER_A(ShieldBlockTrigger, "shield block");
    // The same block, asked for before the threat builders (ShouldShieldBlockFirst).
    class UrgentShieldBlockTrigger : public BuffTrigger
    {
    public:
        UrgentShieldBlockTrigger(PlayerbotAI* ai) : BuffTrigger(ai, "shield block") {}
        std::string getName() override { return "urgent shield block"; }
        bool IsActive() override;
    };
    DEBUFF_TRIGGER(RendDebuffTrigger, "rend");

    class SunderArmorDebuffTrigger : public DebuffTrigger
    {
    public:
        SunderArmorDebuffTrigger(PlayerbotAI* ai) : DebuffTrigger(ai, "sunder armor") {}
        virtual bool IsActive() override;

    private:
        void AnnounceFullStack(Unit* target);
        ObjectGuid announcedTarget;
    };
    // Disarm only strips a target that carries a weapon and only with the
    // rage it costs; anything else fails the cast and stalls the rotation.
    class DisarmDebuffTrigger : public DebuffTrigger
    {
    public:
        DisarmDebuffTrigger(PlayerbotAI* ai) : DebuffTrigger(ai, "disarm") {}

        bool IsActive() override
        {
            if (!DebuffTrigger::IsActive())
                return false;

            if (AI_VALUE2(uint8, "rage", "self target") < WARRIOR_DISARM_RAGE_COST)
                return false;

            Unit* target = GetTarget();
            if (!target)
                return false;

            if (Player* playerTarget = target->ToPlayer())
                return playerTarget->GetWeaponForAttack(BASE_ATTACK, true) != nullptr;

            Creature* creatureTarget = target->ToCreature();
            uint32 const mainHandId = creatureTarget ? creatureTarget->GetVirtualItemId(0) : 0;
            ItemTemplate const* mainHand = mainHandId ? sObjectMgr->GetItemTemplate(mainHandId) : nullptr;
            return mainHand && mainHand->GetClass() == ITEM_CLASS_WEAPON;
        }
    };
    DEBUFF_TRIGGER(DemoralizingShoutDebuffTrigger, "demoralizing shout");
    // The debuff lasts 10 s and the cooldown is 6 s, and any caster's
    // debuff blocks a DebuffTrigger: that capped Mortal Strike at one cast
    // per 10 s and let another warrior's debuff silence it. Core CanCastSpell
    // already enforces rage and cooldown, so fire it on cooldown.
    class MortalStrikeTrigger : public SpellCanBeCastedTrigger
    {
    public:
        MortalStrikeTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "mortal strike") {}
    };
    DEBUFF_ENEMY_TRIGGER(RendDebuffOnAttackerTrigger, "rend");
    CAN_CAST_TRIGGER(RevengeAvailableTrigger, "revenge");
    CAN_CAST_TRIGGER(OverpowerAvailableTrigger, "overpower");
    BUFF_TRIGGER_A(BloodrageBuffTrigger, "bloodrage");
    class PatchwerkShieldSlamTrigger : public Trigger
    {
    public:
        PatchwerkShieldSlamTrigger(PlayerbotAI* ai) : Trigger(ai, "patchwerk shield slam") {}
        bool IsActive() override;
    };
    SNARE_TRIGGER(ConcussionBlowTrigger, "concussion blow");
    SNARE_TRIGGER(HamstringTrigger, "hamstring");
    SNARE_TRIGGER(MockingBlowTrigger, "mocking blow");
    // Spearing Strike is Battle Stance only (client SpellShapeshift mask
    // 65536) and a 20 s cooldown: arm it only from the stance that casts it,
    // so an Arms warrior inside a Berserker dance does not fail the cast.
    class SpearingStrikeTrigger : public SpellCanBeCastedTrigger
    {
    public:
        SpearingStrikeTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "spearing strike") {}
        bool IsActive() override
        {
            return ai->HasAura("battle stance", bot) &&
                (!ai->HasStrategy("fury", BotState::BOT_STATE_COMBAT) || HasFuryWindow()) &&
                SpellCanBeCastedTrigger::IsActive();
        }

    private:
        bool HasFuryWindow();
    };
    // Victory Rush (402927, class-line taught): free damage and a self heal, but
    // only inside the window a killing blow opens (aura 402975). The window is
    // the spell's own usable state, so it is read by id rather than by name.
    class VictoryRushTrigger : public SpellCanBeCastedTrigger
    {
    public:
        VictoryRushTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "victory rush") {}
        bool IsActive() override;
    };
    class MockingBlowTauntTrigger : public LoseAggroTrigger
    {
    public:
        MockingBlowTauntTrigger(PlayerbotAI* ai) : LoseAggroTrigger(ai, "mocking blow taunt") {}

        bool IsActive() override
        {
            Unit* target = AI_VALUE(Unit*, "current target");
            uint32 taunt = AI_VALUE2(uint32, "spell id", "taunt");
            uint32 mocking = AI_VALUE2(uint32, "spell id", "mocking blow");
            // The stance dance drains the bar: the core keeps only what
            // Tactical Mastery allows, so gate on the rage the
            // bot has AFTER the swap, not the pre-swap bar.
            uint32_t rage = AI_VALUE2(uint8, "rage", "self target");
            unsigned tmRank = WarriorTacticalMasteryRank(ai, bot);
            return ShouldMockingBlow(ai->HasSpell("mocking blow"), LoseAggroTrigger::IsActive(),
                taunt && sServerFacade.IsSpellReady(bot, taunt), mocking && sServerFacade.IsSpellReady(bot, mocking),
                target && bot->IsWithinMeleeRange(target),
                RageAfterStanceSwap(ai->HasAura("battle stance", bot), rage, tmRank));
        }
    };
    SNARE_TRIGGER_A(ThunderClapSnareTrigger, "thunder clap");
    DEBUFF_TRIGGER_A(ThunderClapTrigger, "thunder clap");
    // Enough enemies inside the clap's radius for it to be cast whenever it is ready (ShouldThunderClapPack).
    class ThunderClapOnPackTrigger : public SpellCanBeCastedTrigger
    {
    public:
        ThunderClapOnPackTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "thunder clap") {}
        std::string getName() override { return "thunder clap on pack"; }
        bool IsActive() override;
    };
    SNARE_TRIGGER(TauntSnareTrigger, "taunt");
    // The gap closer DecideWarriorGapCloser picks this tick is `kind`.
    class WarriorGapCloserTrigger : public Trigger
    {
    public:
        WarriorGapCloserTrigger(PlayerbotAI* ai, std::string name, WarriorGapCloser kind) : Trigger(ai, name), kind(kind) {}
        virtual bool IsActive() override { return DecideWarriorGapCloser(ai) == kind; }

    private:
        WarriorGapCloser kind;
    };

    SNARE_TRIGGER(InterceptSnareTrigger, "intercept");
    CD_TRIGGER(InterceptCanCastTrigger, "intercept");
    BOOST_TRIGGER_A(DeathWishTrigger, "death wish");

    class RecklessnessTrigger : public BoostTrigger
    {
    public:
        RecklessnessTrigger(PlayerbotAI* ai) : BoostTrigger(ai, "recklessness") {}
        bool IsActive() override;

    protected:
        bool IsBonusTarget(Unit* target) const override;
    };
    INTERRUPT_HEALER_TRIGGER(ShieldBashInterruptEnemyHealerSpellTrigger, "shield bash");
    INTERRUPT_TRIGGER(ShieldBashInterruptSpellTrigger, "shield bash");
    INTERRUPT_HEALER_TRIGGER(PummelInterruptEnemyHealerSpellTrigger, "pummel");
    INTERRUPT_TRIGGER(PummelInterruptSpellTrigger, "pummel");
    INTERRUPT_HEALER_TRIGGER(InterceptInterruptEnemyHealerSpellTrigger, "intercept");
    // The "intercept" action (CastReachTargetSpellAction) closes on and
    // casts at the current target, so this trigger stays on the current
    // target too - it must not point at a different mob than its action
    // charges.
    class InterceptInterruptSpellTrigger : public InterruptSpellTrigger
    {
    public:
        InterceptInterruptSpellTrigger(PlayerbotAI* ai) : InterruptSpellTrigger(ai, "intercept") {}
        virtual Value<Unit*>* GetTargetValue() override { return context->GetValue<Unit*>("current target"); }
    };
    HAS_AURA_TRIGGER(SuddenDeathTrigger, "sudden death");
    HAS_AURA_TRIGGER(TasteForBloodTrigger, "taste for blood");

    class BattleShoutTrigger : public Trigger
    {
    public:
        BattleShoutTrigger(PlayerbotAI* ai) : Trigger(ai, "battle shout") {}

        bool IsActive() override
        {
            static const std::vector<uint32> battleShoutIds = {6673, 5242, 6192, 11549, 11550, 11551, 25289};

            // The shout costs 10 rage; below that the cast fails.
            if (!ShouldBattleShout(AI_VALUE2(uint8, "rage", "self target")))
                return false;

            for (uint32 id : battleShoutIds)
            {
                if (bot->HasAura(id))
                    return false;
            }

            // Skip Battle Shout when a stronger Blessing of Might is up (donor
            // BattleShoutTrigger compares AP values). Tables + rule live in
            // BattleShoutPolicy.h (unit-tested). Own AP scaled by Improved
            // Battle Shout talent (donor COMMANDING_PRESENCE_RANKS are these
            // same Vanilla ids); highest learned rank wins. Spellbook check
            // (not aura): passive talent auras may not be visible.
            static const uint32 impBattleShoutRanks[] = { 12318, 12857, 12858, 12860, 12861 };
            float talentBonus = 0.0f;
            for (int rank = 4; rank >= 0; --rank)
            {
                if (bot->HasSpell(impBattleShoutRanks[rank]))
                {
                    talentBonus = ImprovedBattleShoutBonus(impBattleShoutRanks[rank]);
                    break;
                }
            }
            int32 shoutAp = EffectiveBattleShoutAp(
                BattleShoutAttackPower(AI_VALUE2(uint32, "spell id", "battle shout")), talentBonus);
            if (Aura* might = ai->GetAura("blessing of might", bot))
            {
                if (!ShouldBattleShout(shoutAp, true, BlessingOfMightAttackPower(might->GetSpellInfo()->Id)))
                    return false;
            }
            if (Aura* greaterMight = ai->GetAura("greater blessing of might", bot))
            {
                if (!ShouldBattleShout(shoutAp, true, BlessingOfMightAttackPower(greaterMight->GetSpellInfo()->Id)))
                    return false;
            }
            return true;
        }
    };

    class BerserkerRageBuffTrigger : public TargetOfFearCastTrigger
    {
    public:
        BerserkerRageBuffTrigger(PlayerbotAI* ai) : TargetOfFearCastTrigger(ai) {}
        bool IsActive() override
        {
            // Check for spell cooldown
            uint32 spellid = AI_VALUE2(uint32, "spell id", "berserker rage");
            if (spellid && sServerFacade.IsSpellReady(bot, spellid))
            {
                return TargetOfFearCastTrigger::IsActive();
            }

            return false;
        }
    };

    class SweepingStrikesTrigger : public SpellCanBeCastedTrigger
    {
    public:
        SweepingStrikesTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "sweeping strikes") {}
        bool IsActive() override
        {
            return SpellCanBeCastedTrigger::IsActive();
        }
    };

    class BloodthirstTrigger : public SpellCanBeCastedTrigger
    {
    public:
        BloodthirstTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "bloodthirst") {}
        bool IsActive() override
        {
            return SpellCanBeCastedTrigger::IsActive() && (AI_VALUE2(uint8, "health", "current target") > 20 || ai->IsTank(bot));

        }
    };

    class WhirlwindTrigger : public SpellCanBeCastedTrigger
    {
    public:
        WhirlwindTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "whirlwind") {}
        bool IsActive() override
        {
            return SpellCanBeCastedTrigger::IsActive() && AI_VALUE2(uint8, "health", "current target") > 20;
        }
    };

    class HeroicStrikeTrigger : public SpellCanBeCastedTrigger
    {
    public:
        HeroicStrikeTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "heroic strike") {}
        bool IsActive() override
        {
            // Rage dump, not a builder: hold heroic strike until the bar also
            // pays for the best builder the level has (HeroicStrikeRageFloor
            // explains the three steps), then dump every spare swing above
            // that (donor FuryWarriorStrategy runs HS on "medium rage
            // available" = 40, 79bd4281, which stays the level-40+ floor).
            if (!ShouldHeroicStrike(bot->GetLevel(), AI_VALUE2(uint8, "rage", "self target")))
                return false;
            return SpellCanBeCastedTrigger::IsActive()
                && (AI_VALUE2(uint8, "health", "current target") > 20 || ai->IsTank(bot));
        }
    };

    class SlamTrigger : public SpellCanBeCastedTrigger
    {
    public:
        SlamTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "slam") {}
        bool IsActive() override;
    };

    class MasterStrikeTrigger : public SpellCanBeCastedTrigger
    {
    public:
        MasterStrikeTrigger(PlayerbotAI* ai) : SpellCanBeCastedTrigger(ai, "master strike") {}
        bool IsActive() override
        {
            // Core CanCastSpell enforces cooldown/rage/weapon equip. Require a
            // live melee target so the 30s weapon nuke is not wasted, and a
            // main hand so a mismatched/empty slot cannot burn the cooldown.
            if (!SpellCanBeCastedTrigger::IsActive())
                return false;
            Unit* target = GetTarget();
            if (!target || !target->IsAlive())
                return false;
            return bot->GetWeaponForAttack(BASE_ATTACK, true) != nullptr;
        }
    };

    class FuryHeroicStrikeTrigger : public HeroicStrikeTrigger
    {
    public:
        FuryHeroicStrikeTrigger(PlayerbotAI* ai) : HeroicStrikeTrigger(ai) {}
        std::string getName() override { return "fury heroic strike"; }
        bool IsActive() override;
    };

    class FuryDeathWishTrigger : public DeathWishTrigger
    {
    public:
        FuryDeathWishTrigger(PlayerbotAI* ai) : DeathWishTrigger(ai) {}
        std::string getName() override { return "fury death wish"; }

    protected:
        bool IsBonusTarget(Unit* target) const override;
    };
}
