#pragma once

// Pure rules for automatic crowd control ("auto cc"): when the strategy is
// on by default, which loose adds are candidates, which spells fit a creature
// type, and when a healer leaves a loose add to a damage-dealing party bot.
//
// Core-free so tools/test_auto_cc_policy.cpp can compile and run it alone;
// SliceAiFactory.cpp and CcTargetValue.cpp static_assert the class and
// creature-type numbers against the core's constants.

#include <cstdint>
#include <string>
#include <vector>

#include "CcPermissionPolicy.h"

namespace ai
{
namespace autocc
{
    // Client class ids (SharedDefines.h).
    inline constexpr std::uint8_t ClassWarrior = 1;
    inline constexpr std::uint8_t ClassPaladin = 2;
    inline constexpr std::uint8_t ClassHunter = 3;
    inline constexpr std::uint8_t ClassRogue = 4;
    inline constexpr std::uint8_t ClassPriest = 5;
    inline constexpr std::uint8_t ClassShaman = 7;
    inline constexpr std::uint8_t ClassMage = 8;
    inline constexpr std::uint8_t ClassWarlock = 9;
    inline constexpr std::uint8_t ClassDruid = 11;

    // Creature types (SharedDefines.h).
    inline constexpr std::uint32_t CreatureBeast = 1;
    inline constexpr std::uint32_t CreatureDragonkin = 2;
    inline constexpr std::uint32_t CreatureDemon = 3;
    inline constexpr std::uint32_t CreatureElemental = 4;
    inline constexpr std::uint32_t CreatureUndead = 6;
    inline constexpr std::uint32_t CreatureHumanoid = 7;
    inline constexpr std::uint32_t CreatureCritter = 8;
    inline constexpr std::uint32_t CreatureMechanical = 9;

    // The strategy's default: a bot in a normal party, in the open world or a
    // 5-man dungeon, whose master is a real player or that is on a dungeon run.
    // #1296 (Sagiroth, 2026-12-18): inside dungeons Auto CC is on for every
    // party bot, player-led parties, Group Finder fills and dungeon runs alike;
    // the player's explicit "auto cc off" still wins (DecideAutoCcDefault).
    // Raids keep their free pick, and a battleground is not a party.
    inline bool AutoCcDefaultEnabled(bool hasRealPlayerMaster, bool inParty, bool raidContext,
        bool inDungeonRun, bool inBattleground)
    {
        return (hasRealPlayerMaster || inDungeonRun) && inParty && !raidContext && !inBattleground;
    }

    // AiPlayerbot.DungeonRunAutoCc as it applies to one bot. Without a config line `value` is on, except in a five-man
    // dungeon run (`run` and no `raid`): the proof runs of 1.0 ran without it. A line (`lineSet`) rules everywhere.
    inline bool AutoCcKeyOn(bool value, bool lineSet, bool run, bool raid)
    {
        return value && (lineSet || raid || !run);
    }

    enum class AutoCcDefaultDecision : std::uint8_t
    {
        None = 0,
        Add,
        Remove,
    };

    // The combat-engine change the shared ApplyAutoCcDefault makes from the
    // bot's current rules and the two marker strategies. "auto cc off" is the
    // player's explicit off choice, so it wins over the default; a default
    // "auto cc" is taken back when the default no longer applies.
    inline AutoCcDefaultDecision DecideAutoCcDefault(bool defaultEnabled, bool holdsAutoCc, bool holdsAutoCcOff)
    {
        if (holdsAutoCcOff)
            return holdsAutoCc ? AutoCcDefaultDecision::Remove : AutoCcDefaultDecision::None;
        if (defaultEnabled)
            return holdsAutoCc ? AutoCcDefaultDecision::None : AutoCcDefaultDecision::Add;
        return holdsAutoCc ? AutoCcDefaultDecision::Remove : AutoCcDefaultDecision::None;
    }

    inline char const* AutoCcOnEdit() { return "-auto cc off,+auto cc"; }
    inline char const* AutoCcOffEdit() { return "-auto cc,+auto cc off"; }

    // Rewrite the auto cc tokens of a comma-separated strategy edit so an
    // explicit player choice writes the marker pair. Other tokens are kept
    // as they are; `autoCcOn` resolves a toggle against the live combat engine.
    inline std::string NormalizeAutoCcStrategyEdit(std::string const& change, bool autoCcOn)
    {
        if (change.find("auto cc") == std::string::npos)
            return change;
        std::vector<std::string> out;
        auto addUnique = [&](std::string const& token)
        {
            for (std::string const& existing : out)
                if (existing == token)
                    return;
            out.push_back(token);
        };
        std::size_t from = 0;
        while (true)
        {
            std::size_t const comma = change.find(',', from);
            std::string piece = change.substr(from, comma == std::string::npos ? std::string::npos : comma - from);
            std::size_t first = piece.find_first_not_of(" \t");
            std::size_t last = piece.find_last_not_of(" \t");
            if (first != std::string::npos)
            {
                std::string token = piece.substr(first, last - first + 1);
                char const op = token[0];
                std::size_t nameStart = token.find_first_not_of(" \t", 1);
                std::string name = nameStart == std::string::npos ? std::string() : token.substr(nameStart);
                last = name.find_last_not_of(" \t");
                if (last != std::string::npos)
                    name = name.substr(0, last + 1);
                else
                    name.clear();
                bool const isAutoCc = name == "auto cc";
                bool const isAutoCcOff = name == "auto cc off";
                if ((isAutoCc || isAutoCcOff) && (op == '+' || op == '-' || op == '~'))
                {
                    bool const wantOn = op == '+' ? isAutoCc : (op == '-' ? isAutoCcOff : !autoCcOn);
                    if (wantOn)
                    {
                        addUnique("-auto cc off");
                        addUnique("+auto cc");
                    }
                    else
                    {
                        addUnique("-auto cc");
                        addUnique("+auto cc off");
                    }
                }
                else
                    addUnique(token);
            }
            if (comma == std::string::npos)
                break;
            from = comma + 1;
        }
        std::string result;
        for (std::string const& token : out)
        {
            if (!result.empty())
                result.push_back(',');
            result += token;
        }
        return result;
    }

    enum class Spell : std::uint8_t
    {
        None = 0,
        Polymorph,
        Hibernate,
        ShackleUndead,
        Banish,
        EntanglingRoots,
        FreezingTrap,
        Sap,
        ScareBeast,
        Repentance,
        TurnUndead,
        Fear,
        Seduction,
    };

    inline constexpr std::uint32_t SpellBit(Spell spell)
    {
        return 1u << static_cast<unsigned>(spell);
    }

    inline char const* SpellName(Spell spell)
    {
        switch (spell)
        {
            case Spell::Polymorph: return "polymorph";
            case Spell::Hibernate: return "hibernate";
            case Spell::ShackleUndead: return "shackle undead";
            case Spell::Banish: return "banish";
            case Spell::EntanglingRoots: return "entangling roots";
            case Spell::FreezingTrap: return "freezing trap";
            case Spell::Sap: return "sap";
            case Spell::ScareBeast: return "scare beast";
            case Spell::Repentance: return "repentance";
            case Spell::TurnUndead: return "turn undead";
            case Spell::Fear: return "fear";
            case Spell::Seduction: return "seduction";
            default: return "";
        }
    }

    inline Spell SpellFromName(std::string const& name)
    {
        for (Spell spell : { Spell::Polymorph, Spell::Hibernate, Spell::ShackleUndead, Spell::Banish,
                 Spell::EntanglingRoots, Spell::FreezingTrap, Spell::Sap, Spell::ScareBeast, Spell::Repentance,
                 Spell::TurnUndead, Spell::Fear, Spell::Seduction })
        {
            if (name == SpellName(spell))
                return spell;
        }
        return Spell::None;
    }

    // Which creature types the class spell can land on at all. Immunity and
    // the spell's own target checks still run in the chooser's cast probe;
    // this keeps a mage from picking an undead or a priest from picking a
    // humanoid as the automatic target.
    inline bool SpellFitsCreature(Spell spell, std::uint32_t creatureType)
    {
        switch (spell)
        {
            case Spell::Polymorph:
                return creatureType == CreatureBeast || creatureType == CreatureHumanoid ||
                    creatureType == CreatureCritter;
            case Spell::Hibernate:
                return creatureType == CreatureBeast || creatureType == CreatureDragonkin;
            case Spell::ShackleUndead:
                return creatureType == CreatureUndead;
            case Spell::Banish:
                return creatureType == CreatureDemon || creatureType == CreatureElemental;
            case Spell::EntanglingRoots:
            case Spell::FreezingTrap:
                return true;
            case Spell::Sap:
                return creatureType == CreatureHumanoid;
            case Spell::ScareBeast:
                return creatureType == CreatureBeast;
            case Spell::TurnUndead:
                return creatureType == CreatureUndead;
            case Spell::Repentance:
                return true;
            case Spell::Fear:
                return creatureType != CreatureUndead && creatureType != CreatureMechanical;
            case Spell::Seduction:
                return creatureType == CreatureHumanoid;
            default:
                return false;
        }
    }

    // Spells the automatic pick may use. Fear, Scare Beast and Turn Undead
    // send the mob running into other packs, so they stay assigned-mark only;
    // Sap needs an out-of-combat target and the automatic guard is a group
    // fight. Seduction holds the mob in place while the succubus channels it.
    inline bool SpellAllowedForAutoCc(Spell spell, bool botInCombat)
    {
        switch (spell)
        {
            case Spell::Polymorph:
            case Spell::Hibernate:
            case Spell::ShackleUndead:
            case Spell::Banish:
            case Spell::EntanglingRoots:
            case Spell::FreezingTrap:
            case Spell::Repentance:
            case Spell::Seduction:
                return true;
            case Spell::Sap:
                return !botInCombat;
            default:
                return false;
        }
    }

    inline std::uint32_t SpellPermissionKind(Spell spell)
    {
        return CcPermissions::KindFromSpellName(SpellName(spell));
    }

    // The automatic CC spells a class can carry, from what its spell book
    // knows. `knows(name)` is the caller's spell-book read.
    template <class KnowsSpell>
    inline std::uint32_t KnownAutoCcSpells(std::uint8_t classId, KnowsSpell const& knows)
    {
        auto known = [&](Spell spell)
        {
            return knows(SpellName(spell)) ? SpellBit(spell) : 0u;
        };
        switch (classId)
        {
            case ClassMage:
                return known(Spell::Polymorph);
            case ClassPriest:
                return known(Spell::ShackleUndead);
            case ClassDruid:
                return known(Spell::Hibernate) | known(Spell::EntanglingRoots);
            case ClassWarlock:
                return known(Spell::Banish) | known(Spell::Seduction);
            case ClassHunter:
                return known(Spell::FreezingTrap);
            case ClassPaladin:
                return known(Spell::Repentance);
            case ClassRogue:
                return known(Spell::Sap);
            default:
                return 0u;
        }
    }

    // One spell against one candidate: usable in the bot's current combat
    // state, valid for the creature type, and not denied by the owner. The
    // chooser and the CC-mark hold both use this so a mark is never reserved
    // for a spell that cannot land on it (Hibernate on a humanoid, Polymorph
    // on an undead, Sap in combat, ...).
    inline bool SpellUsableForAutoCcOnCreature(Spell spell, std::uint32_t creatureType, bool botInCombat,
        std::uint32_t deniedMask = 0)
    {
        if (spell == Spell::None)
            return false;
        if (!SpellAllowedForAutoCc(spell, botInCombat))
            return false;
        if (!SpellFitsCreature(spell, creatureType))
            return false;
        std::uint32_t const kind = SpellPermissionKind(spell);
        return kind == 0 || (deniedMask & kind) == 0;
    }

    inline bool CanAutoCcCreature(std::uint32_t knownSpells, std::uint32_t creatureType, bool botInCombat,
        std::uint32_t deniedMask = 0)
    {
        for (Spell spell : { Spell::Polymorph, Spell::Hibernate, Spell::ShackleUndead, Spell::Banish,
                 Spell::EntanglingRoots, Spell::FreezingTrap, Spell::Sap, Spell::Repentance, Spell::Seduction })
        {
            if (!(knownSpells & SpellBit(spell)))
                continue;
            if (!SpellUsableForAutoCcOnCreature(spell, creatureType, botInCombat, deniedMask))
                continue;
            return true;
        }
        return false;
    }

    struct PartyCcMember
    {
        bool alive = false;
        bool sameMap = false;
        bool hasCcKit = false;
        bool isHealer = false;
        bool isTank = false;
        std::uint32_t knownSpells = 0;
        std::uint32_t deniedMask = 0;
    };

    // Whether a healer leaves `creatureType` to another party bot. Only a
    // non-healer with a spell the automatic pick would really cast for this
    // creature counts: mark-only spells (fear, scare beast, turn undead)
    // and denied kinds do not. Two healers deferring to each other
    // would leave the add uncontrolled. A dead, absent, other-map or no-cc-kit
    // member does not count, nor a tank: it is busy holding the pack.
    inline bool HealerDefersToOther(bool selfIsHealer, std::vector<PartyCcMember> const& others,
        std::uint32_t creatureType, bool groupInCombat)
    {
        if (!selfIsHealer)
            return false;
        for (PartyCcMember const& member : others)
        {
            if (!member.alive || !member.sameMap || !member.hasCcKit || member.isHealer || member.isTank)
                continue;
            if (CanAutoCcCreature(member.knownSpells, creatureType, groupInCombat, member.deniedMask))
                return true;
        }
        return false;
    }

    // A mob below this health percentage is already being killed by the
    // damage dealers, so it is not worth a crowd control that could break.
    inline constexpr float AutoCcTargetHealthThresholdPct = 80.0f;
    // A mob the bot already reserved is kept through stray hits down to here.
    inline constexpr float AutoCcKeptHealthPct = 50.0f;
    // Free enemies (not crowd-controlled, not reserved for another caster) it
    // takes before one of them is worth a hold: a loose add with any other
    // enemy up, a mob the tank already holds only in a real pack. With two
    // mobs killing them is quicker.
    inline constexpr std::uint32_t AutoCcMinEnemiesLoose = 2;
    inline constexpr std::uint32_t AutoCcMinEnemiesTanked = 3;
    // A mob with less health than this share of the caster's own (a pirate's
    // parrot) dies before a hold pays off.
    inline constexpr float AutoCcWeakHealthShare = 0.5f;
    // A healer spends mana on a mob the tank holds only with the party healthy.
    inline constexpr float AutoCcHealerManaPct = 60.0f;
    inline constexpr float AutoCcHealerPartyHealthPct = 70.0f;

    // Whether the spell takes a mob off the tank. A root leaves it hitting a
    // tank in reach, a trap has to be laid in the middle of the pack, and
    // Repentance is too short to be worth its cooldown: loose adds only.
    inline bool SpellHoldsTankedMob(Spell spell)
    {
        switch (spell)
        {
            case Spell::Polymorph:
            case Spell::Hibernate:
            case Spell::ShackleUndead:
            case Spell::Banish:
            case Spell::Seduction:
                return true;
            default:
                return false;
        }
    }

    inline bool HealerMayHoldTanked(float manaPct, float lowestPartyHealthPct)
    {
        return manaPct >= AutoCcHealerManaPct && lowestPartyHealthPct >= AutoCcHealerPartyHealthPct;
    }

    struct AutoCcCandidateFacts
    {
        bool inWorld = false;
        bool inGroup = false;
        bool raid = false;                     // raids keep the loose-add rule
        std::uint32_t liveEnemies = 0;         // free ones, the candidate included
        bool boss = false;
        bool weak = false;                     // a critter, or it dies faster than a hold is worth
        bool victimIsGroupMember = false;
        bool victimIsGroupPet = false;
        bool victimIsTank = false;
        bool tankAttackingOrTargeting = false;
        bool playerFights = false;             // a human member's victim or target
        bool ordered = false;                  // a bot has a player's order on it
        bool killPick = false;                 // the boss plan or a kill_first row sends a bot at it
        bool holdsTanked = false;              // SpellHoldsTankedMob
        bool selfIsHealer = false;
        bool healerSpared = false;             // HealerMayHoldTanked
        float healthPct = 100.0f;
        bool periodicDamage = false;
        bool marked = false;
        bool alreadyCrowdControlled = false;
        bool botAlreadyCcing = false;
        bool healerDefers = false;
        bool reservedByOther = false;
        bool kept = false;                     // this bot has it reserved
        std::uint8_t breaks = 0;               // holds the party broke on it
        std::uint8_t maxBreaks = 2;
    };

    // Why the mob is no automatic candidate, or null when it is: an unmarked
    // enemy in a group fight, on a member or on the tank, that nobody means to
    // kill now (the tank, a human, a player's order), healthy, without periodic
    // damage, free, and not a second mob for this bot. Bots already hitting it
    // do not block: they leave a reserved mob. The assigned CC mark is handled
    // before this rule and always wins.
    inline char const* AutoCcRefusal(AutoCcCandidateFacts const& facts)
    {
        if (!facts.inWorld || !facts.inGroup)
            return "no-group";
        if (facts.marked)
            return "marked";
        if (facts.boss)
            return "boss";
        if (facts.weak)
            return "weak";
        if (!facts.victimIsGroupMember && !facts.victimIsGroupPet)
            return "no-victim";
        if (facts.tankAttackingOrTargeting)
            return "tank-target";
        if (facts.playerFights)
            return "player-target";
        if (facts.ordered)
            return "player-order";
        if (facts.killPick)
            return "kill-pick";
        if (facts.alreadyCrowdControlled)
            return "held";
        if (facts.botAlreadyCcing)
            return "busy";
        if (facts.reservedByOther)
            return "reserved";
        if (facts.breaks >= facts.maxBreaks)
            return "breaks";
        if (facts.healerDefers)
            return "healer-defers";
        if (facts.victimIsTank && (facts.raid || !facts.holdsTanked))
            return "on-tank";
        if (facts.victimIsTank && !facts.kept && facts.selfIsHealer && !facts.healerSpared)
            return "healer-busy";
        if (facts.liveEnemies < (facts.victimIsTank && !facts.kept ? AutoCcMinEnemiesTanked : AutoCcMinEnemiesLoose))
            return "few-enemies";
        if (facts.healthPct < (facts.kept ? AutoCcKeptHealthPct : AutoCcTargetHealthThresholdPct))
            return "hurt";
        if (facts.periodicDamage)
            return "dotted";
        return nullptr;
    }

    inline bool IsAutoCcTarget(AutoCcCandidateFacts const& facts)
    {
        return AutoCcRefusal(facts) == nullptr;
    }

    struct AutoCcRank
    {
        bool kept = false;
        bool caster = false;
        bool ranged = false;       // hits its victim from afar
        bool loose = false;        // on somebody who is no tank
        bool fought = false;       // a member is hitting it
        float tankDistance = 0.0f; // yards from the group's tank
    };

    // The better of two candidates: the one already reserved, then a caster and
    // a mob that shoots from afar (the tank cannot bring them to the pack, a
    // loose melee mob he can), then a loose add, then one nobody hits yet, then
    // the one farthest from the tank's area attacks.
    inline bool AutoCcBetter(AutoCcRank const& a, AutoCcRank const& b)
    {
        if (a.kept != b.kept)
            return a.kept;
        if (a.caster != b.caster)
            return a.caster;
        if (a.ranged != b.ranged)
            return a.ranged;
        if (a.loose != b.loose)
            return a.loose;
        if (a.fought != b.fought)
            return !a.fought;
        return a.tankDistance > b.tankDistance;
    }
}
}
