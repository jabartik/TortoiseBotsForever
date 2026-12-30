
#include "playerbot/GroupMembers.h"
#include "playerbot/playerbot.h"
#include "Config.h"
#include "host/TbLiveKeys.h"
#include "host/TbSpellHelpers.h"
#include "GenericActions.h"
#include "AttackAction.h"
#include "MovementActions.h"
#include "playerbot/PlayerbotFactory.h"
#include "host/TbPetHelpers.h"
#include "playerbot/strategy/values/DpsTargetValue.h"
#include "playerbot/strategy/values/AttackersValue.h"
#include "playerbot/policy/combat/RunnerGuardPolicy.h"
#include "host/run/TbRunHooks.h"
#include "host/run/TbRunPlan.h"   // fu-pet-stays-at-stand-1215: the member's stand-pull leash read
#include "playerbot/LedgeHoldGlue.h" // #1265 ledge hold v3: the pet is not sent past the ledge line nor recalled off the bridge
#include <algorithm>
#include <cstring>
#include <vector>
#include <unordered_map>
#include "../../../runtime/policy/pet/PetUpkeepPolicy.h"
#include "../../../runtime/HunterPetPolicy.h"
#include "../../../runtime/PetRevivePolicy.h"
#include "../../../runtime/policy/pet/PetSpellRankPolicy.h"
#include "../../../runtime/policy/pet/PetGrimoirePolicy.h"
#include "../../../runtime/policy/pet/WarlockPetPolicy.h"
#include "../../../runtime/policy/pet/PetTauntPolicy.h"
#include "../../../runtime/AttackOrderPolicy.h"

using namespace ai;

bool MeleeAction::isUseful()
{
    // A party healer never melees (its swing stays off, HealerMayArmMeleeSwing).
    // The off-spec kit's melee fallback must not point it at a mob the heal
    // and damage rows already manage; only a solo healer uses it.
    if (!TortoiseBots::HealerMayArmMeleeSwing(ai->IsHeal(bot), bot->GetGroup() != nullptr))
        return false;

    // Already swinging at the current target and facing it: nothing to do.
    // Unit::Attack would refuse the same victim, so running melee only
    // logged "melee - FAILED" every tick. USELESS lets the tick fall through
    // to lower actions (a success here would end it and starve them).
    // A bot that turned away still runs melee, which faces the target again.
    Unit* target = GetTarget();
    if (target && bot->GetVictim() == target &&
        TortoiseBots::IsAlreadyAttackingTarget(true, ArmsMeleeSwing(), bot->HasUnitState(UNIT_STATE_MELEE_ATTACKING)) &&
        sServerFacade.isInFront(bot, target, sPlayerbotAIConfig.sightDistance, CAST_ANGLE_IN_FRONT))
        return false;
    return true;
}

NextAction** MeleeAction::getPrerequisites()
{
    // A solo healer's kit has no "close" strategy, so the fallback armed the
    // swing from wherever the bot stood: with no damage spell that lands, the
    // target stayed at full health out of melee reach for the whole fight.
    // Only the melee fallback carries the reach; a grouped healer never runs
    // it, and a ranged bot keeps its spell rows ahead of the idle row.
    if (TortoiseBots::HealerMayArmMeleeSwing(ai->IsHeal(bot), bot->GetGroup() != nullptr))
        return NextAction::merge(NextAction::array(0, new NextAction("reach melee"), NULL), AttackAction::getPrerequisites());
    return AttackAction::getPrerequisites();
}

bool UpdateStrategyDependenciesAction::Execute(Event& event)
{
    if (!strategiesToAdd.empty() || !strategiesToRemove.empty())
    {
        // One list per bot state instead of one call per strategy. Every call
        // ends in a full rebuild of that engine's triggers, and the rebuild
        // only has to happen once the whole set is in place. Additions stay
        // ahead of removals, as before.
        std::map<BotState, std::string> changesPerState;

        for (const StrategyToUpdate* strategy : strategiesToAdd)
        {
            std::string& line = changesPerState[strategy->state];
            if (!line.empty())
                line += ",";

            line += "+" + strategy->name;
        }

        for (const StrategyToUpdate* strategy : strategiesToRemove)
        {
            std::string& line = changesPerState[strategy->state];
            if (!line.empty())
                line += ",";

            line += "-" + strategy->name;
        }

        for (std::map<BotState, std::string>::const_iterator i = changesPerState.begin(); i != changesPerState.end(); ++i)
            ai->ChangeStrategy(i->second, i->first);

        return true;
    }

    return false;
}

bool UpdateStrategyDependenciesAction::isUseful()
{
    if (!strategiesToUpdate.empty())
    {
        strategiesToAdd.clear();
        strategiesToRemove.clear();
        for (const StrategyToUpdate& strategy : strategiesToUpdate)
        {
            // Ignore if the strategies required are not found
            bool requiredStrategyMissing = false;
            for (const std::string& strategyRequired : strategy.strategiesRequired)
            {
                // Check if the strategy required has any aliases
                std::vector<std::string> strategyRequiredAliases = { strategyRequired };
                if (strategyRequired.find("/") != std::string::npos)
                {
                    strategyRequiredAliases.clear();
                    std::string alias;
                    std::stringstream ss(strategyRequired);
                    while (std::getline(ss, alias, '/'))
                    {
                        strategyRequiredAliases.push_back(alias);
                    }
                }

                bool synonymFound = false;
                for (const std::string& strategyRequiredAlias : strategyRequiredAliases)
                {
                    if (ai->HasStrategy(strategyRequiredAlias, strategy.state))
                    {
                        synonymFound = true;
                        break;
                    }
                }

                if (!synonymFound)
                {
                    requiredStrategyMissing = true;
                    break;
                }
            }

            if (requiredStrategyMissing)
            {
                // Check if we need to remove the strategy
                if (ai->HasStrategy(strategy.name, strategy.state))
                {
                    strategiesToRemove.emplace_back(&strategy);
                }
            }
            else
            {
                // Check if we need to add the strategy
                if (!ai->HasStrategy(strategy.name, strategy.state))
                {
                    strategiesToAdd.emplace_back(&strategy);
                }
            }
        }
    }

    return !strategiesToAdd.empty() || !strategiesToRemove.empty();
}

namespace
{
// A pool warlock is made at its level with the gear and coin of that level; its demon starts with the books of that level the
// same way, in the bot's first hour of play. Later ranks are bought (host/TbPetGrimoire.h).
bool DemonStartsWithBooks(Player* bot)
{
    return bot->GetClass() == CLASS_WARLOCK && sRandomBotFacade.IsRandomBot(bot) &&
        bot->GetTotalPlayedTime() < TortoiseBots::DEMON_STARTER_BOOKS_PLAYED_SEC;
}

template <typename Fn>
void ForEachMissingStarterBook(Player* bot, Pet* pet, Fn&& fn)
{
    TortoiseBots::ForEachWarlockWantedSpell(pet->GetEntry(), pet->GetLevel(), [&](TortoiseBots::PetWantedSpell wanted)
    {
        TortoiseBots::PetGrimoire const* book = TortoiseBots::FindPetGrimoireBySpell(wanted.spellId);
        if (book && bot->GetLevel() >= book->minLevel && !pet->HasSpell(wanted.spellId) &&
            sSpellMgr->GetSpellInfo(wanted.spellId, DIFFICULTY_NONE))
            fn(wanted.spellId);
    });
}
}

bool InitializePetAction::Execute(Event& event)
{
    (void)event;
    Pet* pet = bot->GetPet();
    // A live pet is NEVER re-created here: factory.InitPet() ends in
    // SetDeathState(JUST_DIED) ("force dismiss to fix missing flags"), so the
    // InitPet path below runs only when no pet is out (a dismissed row still
    // in character_pet is re-called by InitPet without harming anything live).
    if (pet && PlayerbotFactory::PetAutoTrainAllowed(bot) && DemonStartsWithBooks(bot))
    {
        ForEachMissingStarterBook(bot, pet, [pet](uint32 spellId)
        {
            tbhost::pet::LearnSpell(pet, spellId);
            if (pet->HasSpell(spellId) && !TbSpellHelpers::IsPassive(spellId))
                tbhost::pet::ToggleAutocast(pet, spellId, TortoiseBots::ShouldPetSpellAutocastDefault(spellId));
        });
        return true;
    }
    if (pet && PlayerbotFactory::PetAutoTrainAllowed(bot) && bot->GetClass() == CLASS_HUNTER)
    {
        // Rank upkeep on a LIVE pet: the same planner drives the check in
        // isUseful, so this changes exactly what the check named.
        // PET-3: the teach tick pins autocast per spell; taunt spells follow
        // the same situation read as the sweep so a fresh rank doesn't flip
        // Growl/Torment back on under a live tank until the next sweep.
        bool const tauntAllowed = ai::IsPetTauntAllowed(ai, bot);
        auto autocastDefault = [tauntAllowed](uint32 spellId)
        {
            if (TortoiseBots::IsPetTauntSpell(spellId) && !tauntAllowed)
                return false;
            return TortoiseBots::ShouldPetSpellAutocastDefault(spellId);
        };
        PlayerbotFactory::TrainHunterPet(bot, pet, true, autocastDefault);
        return true;
    }
    if (pet)
        return true;
    // Creation path: no live pet. This is the only path that may call InitPet.
    PlayerbotFactory factory(bot, bot->GetLevel(), ITEM_QUALITY_LEGENDARY);
    factory.InitPet();
    factory.InitPetSpells();
    return true;
}

bool InitializePetAction::isUseful()
{
    if (bot->GetClass() == CLASS_HUNTER)
    {
        bool const playerOrdered = ai->PlayerPetCallOrdered() ||
            (bot->GetPet() && ai->PlayerPetOrdered(bot->GetPet()->GetGUID()));
        if (TortoiseBots::HunterLoneWolfKeepsPetAway(
                tbhost::livekeys::Get().hunterLoneWolf,
                bot->HasSpell(TortoiseBots::kHunterLoneWolfSpellId), playerOrdered))
            return false;
    }

    // A hunter has no pet before the Tame Beast trainer tier (spell 1515,
    // baseLevel 10 in tw_world.spell_template). Gate before the character_pet
    // lookup below so a level-1 hunter neither creates a pet nor re-queries
    // the character DB every time the strategy's "often" trigger fires.
    if (bot->GetClass() == CLASS_HUNTER && bot->GetLevel() < TortoiseBots::HUNTER_PET_MIN_LEVEL)
        return false;

    // Rank upkeep on a live pet (AiPlayerbot.PetAutoTrain / PetAutoTrainAlts).
    // Cheap enough for the "often" trigger: a handful of map lookups.
    if (Pet* pet = bot->GetPet())
    {
        ai->SetPetAbandoned(false);
        // Presence-flip tracking for the stored-pet cache below.
        storedPetLookup.ShouldQuery(true, time(nullptr));
        if (!PlayerbotFactory::PetAutoTrainAllowed(bot))
            return false;
        if (DemonStartsWithBooks(bot))
        {
            bool missing = false;
            ForEachMissingStarterBook(bot, pet, [&missing](uint32) { missing = true; });
            return missing;
        }
        // Any other demon learns from Grimoires the bot buys (host/TbPetGrimoire.h).
        return bot->GetClass() == CLASS_HUNTER &&
            PlayerbotFactory::TrainHunterPet(bot, pet, false, [](uint32) { return true; });
    }

    // Only for random bots with item cheats enabled
    if ((ai->HasCheat(BotCheatMask::item) && sPlayerbotAIConfig.IsInRandomAccountList(bot->GetSession()->GetAccountId())) ||
        // Or if alt bot and autoLearnTrainerSpells is true
        (!sPlayerbotAIConfig.IsInRandomAccountList(bot->GetSession()->GetAccountId()) && sPlayerbotAIConfig.autoLearnTrainerSpells))
    {
        if (bot->GetClass() == CLASS_HUNTER)
        {
            if (ai->IsPetAbandoned())
                return false;
            // Issue #1178: the character_pet query below runs on the "often"
            // trigger, but its answer only changes when the pet state changes.
            // Ask the cache first; it re-queries at most once per live-pet
            // presence flip (tame/summon/dismiss/death) or 60 s, so a hunter
            // with a stored but not-live pet stops hitting the character DB
            // every 5 ticks. StoredPetLookupCache::kRecheckSeconds bounds the
            // staleness of answers for row changes no flip can show (e.g.
            // abandoning a pet from a stable slot).
            // No live pet here: the live-pet case returned above.
            bool hasTamedPet = false;
            if (storedPetLookup.ShouldQuery(false, time(nullptr)))
            {
                // T: a `character_pet` row of the current or a stable slot; F: an active slot of the pet stable (P11, G1).
                hasTamedPet = tbhost::pet::HasStoredPet(bot);
                storedPetLookup.Store(time(nullptr), hasTamedPet);
            }
            else
            {
                hasTamedPet = storedPetLookup.CachedHasStoredPet();
            }
            // A stored pet that is not out yet: Call Pet brings it back,
            // nothing to create.
            return !hasTamedPet;
        }
    }

    return false;
}

bool SetPetAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    std::string command = event.GetParam();

    // Extract the command and the parameters
    std::string parameter;
    size_t spacePos = command.find_first_of(" ");
    if (spacePos != std::string::npos)
    {
        parameter = command.substr(spacePos + 1);
        command = command.substr(0, spacePos);
    }

    Pet* pet = bot->GetPet();
    if (pet)
    {
        if (command == "autocast")
        {
            const std::string& spellName = parameter;
            if (!spellName.empty())
            {
                const uint32 spellId = AI_VALUE2(uint32, "spell id", spellName);
                if (pet->HasSpell(spellId) && TbSpellHelpers::IsAutocastable(spellId))
                {
                    auto IsAutocastActive = [&pet, &spellId]() -> bool
                    {
                        for (AutoSpellList::iterator i = pet->m_autospells.begin(); i != pet->m_autospells.end(); ++i)
                        {
                            if (*i == spellId)
                            {
                                return true;
                            }
                        }

                        return false;
                    };

                    const bool autocastActive = IsAutocastActive();
                    tbhost::pet::ToggleAutocast(pet, spellId, !autocastActive);
                    // PET-3: an ordered taunt beats the group-tank sweep.
                    if (TortoiseBots::IsPetTauntSpell(spellId))
                        ai->SetPetTauntAutocastOrdered();

                    std::ostringstream out;
                    out << (autocastActive ? "Disabling" : "Enabling") << " pet autocast for ";
                    out << ChatHelper::formatSpell(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE));
                    ai->TellPlayer(GetMaster(), out);

                    return true;
                }
                else
                {
                    ai->TellPlayer(requester, "I can't set to autocast that spell.");
                }
            }
            else
            {
                ai->TellPlayer(requester, "Please specify a pet spell to set the autocast.");
            }
        }
        else if (command == "aggressive")
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetGUID();
            const uint8 flag = ACT_REACTION;
            const uint32 spellId = REACT_AGGRESSIVE;
            const uint32 data = (flag << 24) | spellId;

            if (!tbhost::pet::HandlePetOrder(bot, pet, data, ObjectGuid()))
                return false;
            bot->PetSpellInitialize();
            ai->YieldPetStanceHolds();
            ai->NotePlayerPetOrder(petGuid);  // an explicit order: the stand leash yields this pet

            ai->TellPlayer(requester, "Setting pet to aggressive mode");
            return true;
        }
        else if (command == "defensive")
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetGUID();
            const uint8 flag = ACT_REACTION;
            const uint32 spellId = REACT_DEFENSIVE;
            const uint32 data = (flag << 24) | spellId;

            if (!tbhost::pet::HandlePetOrder(bot, pet, data, ObjectGuid()))
                return false;
            bot->PetSpellInitialize();
            ai->YieldPetStanceHolds();
            ai->NotePlayerPetOrder(petGuid);  // an explicit order: the stand leash yields this pet

            ai->TellPlayer(requester, "Setting pet to defensive mode");
            return true;
        }
        else if (command == "passive")
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetGUID();
            const uint8 flag = ACT_REACTION;
            const uint32 spellId = REACT_PASSIVE;
            const uint32 data = (flag << 24) | spellId;

            if (!tbhost::pet::HandlePetOrder(bot, pet, data, ObjectGuid()))
                return false;
            bot->PetSpellInitialize();
            ai->YieldPetStanceHolds();
            ai->NotePlayerPetOrder(petGuid);  // an explicit order: the stand leash yields this pet

            ai->TellPlayer(requester, "Setting pet to passive mode");
            return true;
        }
        else if (command == "follow")
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetGUID();
            const ObjectGuid& targetGuid = ObjectGuid();
            const uint8 flag = ACT_COMMAND;
            const uint32 spellId = COMMAND_FOLLOW;
            const uint32 command = (flag << 24) | spellId;

            if (!tbhost::pet::HandlePetOrder(bot, pet, command, targetGuid))
                return false;
            ai->NotePlayerPetOrder(ObjectGuid());  // a follow order hands the pet back to the leash

            ai->TellPlayer(requester, "Setting pet to follow me");
            return true;
        }
        else if (command == "stay")
        {
            // Send pet action packet
            const ObjectGuid& petGuid = pet->GetGUID();
            const ObjectGuid& targetGuid = ObjectGuid();
            const uint8 flag = ACT_COMMAND;
            const uint32 spellId = COMMAND_STAY;
            const uint32 command = (flag << 24) | spellId;

            if (!tbhost::pet::HandlePetOrder(bot, pet, command, targetGuid))
                return false;
            ai->NotePlayerPetOrder(petGuid);  // an explicit order: the stand leash yields this pet

            ai->TellPlayer(requester, "Setting pet to stay in place");
            return true;
        }
        else if (command == "attack")
        {
            if (!requester->GetTarget().IsEmpty())
            {
                if (TortoiseBots::run::AvoidHeldTarget(bot, ai->GetUnit(requester->GetTarget())))
                    return false;
                constexpr uint32 PET_IMP = 416;
                constexpr uint32 PHASE_SHIFT = 4511;
                if (bot->GetClass() == CLASS_WARLOCK &&
                    pet->HasReactState(REACT_PASSIVE) &&
                    pet->GetEntry() == PET_IMP && pet->HasAura(PHASE_SHIFT))
                {
                    ai->TellPlayer(requester, "Pet has Phase Shift active, cannot attack");
                    return false;
                }

                // Send pet action packet
                const ObjectGuid& petGuid = pet->GetGUID();
                const ObjectGuid targetGuid = requester->GetTarget();
                const uint8 flag = ACT_COMMAND;
                const uint32 spellId = COMMAND_ATTACK;
                const uint32 command = (flag << 24) | spellId;

                if (!tbhost::pet::HandlePetOrder(bot, pet, command, targetGuid))
                    return false;
                ai->NotePlayerPetOrder(petGuid);  // an explicit order: the stand leash yields this pet

                ai->TellPlayer(requester, "Sending pet to attack");
                return true;
            }
            else
            {
                ai->TellPlayer(requester, "Please select a target to attack");
            }
        }
        else if (command == "dismiss")
        {
            if (pet->getPetType() == HUNTER_PET)
            {
                if (ai->DoSpecificAction("dismiss pet", event, true))
                {
                    ai->NotePlayerPetOrder(ObjectGuid());
                    ai->ChangeStrategy("-pet", BotState::BOT_STATE_COMBAT);
                    ai->ChangeStrategy("-pet", BotState::BOT_STATE_NON_COMBAT);
                    ai->TellPlayer(requester, "Dismissing pet");
                    return true;
                }
                else
                {
                    ai->TellPlayer(requester, "I can't dismiss my pet");
                }
            }
            else
            {
                // Restore any parked stance before RemovePet saves it; reinstate it if dismissal fails.
                int const prevReact = ai->PreparePetStanceForDismiss();
                bool const gone = tbhost::pet::DismissCommand(bot, pet);
                ai->FinishPetDismiss(prevReact, gone);
                if (!gone)
                    return false;

                ai->NotePlayerPetOrder(ObjectGuid());
                ai->ChangeStrategy("+pet", BotState::BOT_STATE_COMBAT);
                ai->ChangeStrategy("+pet", BotState::BOT_STATE_NON_COMBAT);
                ai->ChangeStrategy("-pet", BotState::BOT_STATE_COMBAT);
                ai->ChangeStrategy("-pet", BotState::BOT_STATE_NON_COMBAT);
                ai->TellPlayer(requester, "Dismissing pet");

                return true;
            }
        }
        else if (command == "abandon")
        {
            if (bot->GetClass() == CLASS_HUNTER)
            {
                //std::unique_ptr<WorldPacket> packet(new WorldPacket(CMSG_PET_ABANDON, 8));
                //*packet << pet->getObjectGuid();
                //bot->GetSession()->QueuePacket(packet.release());

                // Send pet action packet
                const ObjectGuid& petGuid = pet->GetGUID();

                tbhost::pet::AbandonPet(bot->GetSession(), petGuid);

                return true;
            }
            else
            {
                ai->TellPlayer(requester, "Please specify a pet command (Like autocast).");
            }
        }
        else
        {
            ai->TellPlayer(requester, "Please specify a pet command (Like autocast).");
        }
    }
    else if (command == "call")
    {
        if (bot->GetClass() == CLASS_HUNTER || bot->GetClass() == CLASS_WARLOCK)
        {
            ai->NotePlayerPetCallOrder();
            ai->ChangeStrategy("+pet", BotState::BOT_STATE_COMBAT);
            ai->ChangeStrategy("+pet", BotState::BOT_STATE_NON_COMBAT);
            ai->TellPlayer(requester, "Calling my pet");
            return true;
        }
        else
        {
            ai->TellPlayer(requester, "I can't call any pets");
        }
    }
    else
    {
        ai->TellPlayer(requester, "I don't have any pets");
    }

    return false;
}

bool TogglePetSpellAutoCastAction::isPossible()
{
    // A player who owns, hired or groups with the bot sets its pet's
    // autocast themselves (`pet autocast`), and this must not override
    // them; the one exception is PET-3's taunt stand-down, kept until the
    // player orders a taunt (runtime/PetTauntPolicy.h ShouldSweepPetSpell).
    return bot->GetPet() != nullptr &&
        (!ai->HasRealPlayerMaster() || !ai->IsPetTauntAutocastOrdered());
}

// PET-3: live input gathering for runtime/PetTauntPolicy.h. Solo bots skip
// the member walk (no group, pet is the tank); grouped bots look for any
// member filling the tank role — real players via talents/forced role, bots
// via tank strategy — using the same IsTank read the rest of the AI uses.
bool ai::IsPetTauntAllowed(PlayerbotAI* ai, Player* bot)
{
    if (!bot || !bot->GetGroup())
        return true;
    TortoiseBots::PetTauntInputs inputs;
    inputs.grouped = true;
    for (Player* member : LiveGroupMembers(bot->GetGroup()))
    {
        if (!member || member == bot)
            continue;
        // A dead tank holds nothing: the pet is the fallback until the tank
        // is back up.
        if (!member->IsAlive())
            continue;
        if (PlayerbotAI::IsTank(member))
        {
            inputs.tankInGroup = true;
            break;
        }
    }
    return TortoiseBots::ShouldPetTaunt(inputs);
}

// Autonomous autocast sweep (E01): ported from mod-playerbots
// TogglePetSpellAutoCastAction, adapted to the 1.12 APIs. The donor reads
// SpellInfo::IsAutocastable plus a rank-prune of m_autospells; here passive
// spells are skipped via IsPassiveSpell (the cmangos-compat-shim documents
// that 1.12 has no separate NO_AUTOCAST_AI bit, and Pet::ToggleAutocast
// refuses passives the same way) and stale autocast entries are pruned via
// Pet::HasSpell, which already excludes PETSPELL_REMOVED. Returns true only
// when something changed, like the donor: at relevance 60 a no-op "success"
// took the bot's only decision of the visit, and a pool bot visited every
// ~15 s at 2000 bots then never moved.
bool TogglePetSpellAutoCastAction::Execute(Event& /*event*/)
{
    Pet* pet = bot->GetPet();
    if (!pet)
        return false;

    // PET-3: Growl/Torment autocast follows the taunt situation — on while
    // the pet must hold aggro (solo or tankless group), off when grouped
    // with a real tank. Computed once per sweep (the "has pet" trigger
    // throttles this), not per spell.
    bool const tauntAllowed = ai::IsPetTauntAllowed(ai, bot);
    // With a real-player master (the player's party, or hired) only the
    // taunts are swept, so Growl/Torment stop peeling off the party's tank.
    bool const playerMaster = ai->HasRealPlayerMaster();
    bool const tauntOrdered = ai->IsPetTauntAutocastOrdered();

    bool changed = false;
    std::vector<uint32> stale;
    if (!playerMaster)
        for (uint32 autocast : pet->m_autospells)
            if (!pet->HasSpell(autocast))
                stale.push_back(autocast);
    for (uint32 spellId : stale)
    {
        auto it = std::find(pet->m_autospells.begin(), pet->m_autospells.end(), spellId);
        if (it != pet->m_autospells.end())
        {
            pet->m_autospells.erase(it);
            changed = true;
        }
    }

    // The spells the pet knows that are not removed (T m_petSpells, F m_spells: PetSpellIdsCompat), a snapshot: a toggle never walks a changing map.
    {
        for (uint32 const spellId : tbhost::pet::SpellIds(pet))
        {
            if (TbSpellHelpers::IsPassive(spellId))
                continue;
            if (!TortoiseBots::ShouldSweepPetSpell(playerMaster, tauntOrdered,
                    TortoiseBots::IsPetTauntSpell(spellId)))
                continue;

            bool active = std::find(pet->m_autospells.begin(), pet->m_autospells.end(), spellId) != pet->m_autospells.end();
            bool const disabled = TortoiseBots::IsDisabledPetAutocast(spellId) ||
                (TortoiseBots::IsPetTauntSpell(spellId) && !tauntAllowed);
            TortoiseBots::PetAutocastDecision decision =
                TortoiseBots::DecidePetAutocast(active, disabled);
            if (decision == TortoiseBots::PetAutocastDecision::LeaveAlone)
                continue;

            tbhost::pet::ToggleAutocast(pet, spellId, decision == TortoiseBots::PetAutocastDecision::Enable);
            // Counted only when the toggle took: a spell the core refuses would
            // otherwise "change" on every visit and hog the bot again.
            if (active != (std::find(pet->m_autospells.begin(), pet->m_autospells.end(), spellId) != pet->m_autospells.end()))
                changed = true;
        }
    }

    return changed;
}

bool SetPetStanceAction::isPossible()
{
    // Pool bots only: a player who owns or hired the bot sets its pet's
    // autocast and stance themselves, and this must not override them.
    return bot->GetPet() != nullptr && !ai->HasRealPlayerMaster();
}

// Autonomous stance pin (E01): ported from mod-playerbots SetPetStanceAction
// with the donor's DefaultPetStance config collapsed to our invariant —
// PlayerbotFactory::InitPet seeds REACT_DEFENSIVE and
// AttackAction::CanPetAttack refuses REACT_PASSIVE, so defensive is the only
// stance the autonomous path may set; explicit player orders still go
// through SetPetAction (pet aggressive/defensive/passive packets). Covers
// the main pet plus every guardian (totems skipped); returns false with no
// pet so the "new pet" node stays silent instead of no-op OK.
bool SetPetStanceAction::Execute(Event& /*event*/)
{
    Pet* pet = bot->GetPet();
    if (!pet)
        return false;

    // The charm hold owns the stance while a creature-charmed group member is up: keep the pet parked.
    if (ai->IsCharmPetHoldActive())
        return true;

    // The stand-pull leash parked the pet (passive, called back to the stand): its stance is the leash's until it lets go
    // (fu-pet-stays-at-stand-1215).
    if (ai->IsStandLeashPetParked())
        return true;

    pet->SetReactState(REACT_DEFENSIVE);

    struct ApplyStance
    {
        void operator()(Unit* unit) const
        {
            Creature* creature = dynamic_cast<Creature*>(unit);
            if (!creature || creature->IsTotem())
                return;
            creature->SetReactState(REACT_DEFENSIVE);
        }
    };
    tbhost::pet::ForAllGuardians(bot, ApplyStance());

    return true;
}


// dmn-r10: a pet already on a unit the stand pull's leash holds it from (the window: any unit; the fight: past the chase edge of the stand)
// is recalled to its owner (COMMAND_FOLLOW, the packet the fight-end and the hazard step already send), once per kStandLeashPetRecallMs.
// fu-pet-stays-at-stand-1215: the stand-pull pet stay (AiPlayerbot.DungeonRunStandPullPetStay). Reads the member's own leash (the
// same read as the other stand-leash exits, never the phase-gated facts) and the judge in StandPullLeashPolicy.h. True when it acted
// (park, keep or release); false when the old recall below should run (None). The follow order shares the caller's throttle map.
static bool StandLeashPetStayStep(PlayerbotAI* ai, Player* bot, std::unordered_map<uint64, uint32>& lastRecall, uint32 throttleMs)
{
    if (!ai || !bot)
        return false;
    bool const keyOn = sPlayerbotAIConfig.dungeonRunStandPullPetStay;
    Pet* const pet = bot->GetPet();
    if (pet && pet->IsAlive() && pet->IsInWorld() && !ai->PlayerPetOrdered(pet->GetGUID()) &&
        !ai::StandPullPlayerOrdered(ai, pet->GetVictim()) &&
        (TortoiseBots::run::TankFetchHoldsMember(bot) || TortoiseBots::run::BossDoorGatherHoldsMember(bot)))
    {
        bool const hadVictim = pet->GetVictim() != nullptr;
        ai->ParkPetForStandLeash();
        if (hadVictim)
            ai::LedgeHoldNetPetRecall(ai, bot, pet, true);
        return true;
    }
    // Key off (or no pet) and nothing parked by the leash: the old body runs, as before the key existed. A park the key turned off is released below.
    if (!ai->IsStandLeashPetParkedByLeash() && (!keyOn || !pet))
        return false;
    ai::StandPullLeash leash;
    bool tankFighting = false;
    uint64 tankTarget = 0;
    ai::StandLeashPetFacts f;
    f.keyOn = keyOn;
    f.leashRead = TortoiseBots::run::StandLeashOfMember(bot, leash, tankFighting, tankTarget);
    f.ownerIsLead = TortoiseBots::run::StandLeashLeadOfMember(bot);
    f.ownerAlive = bot->IsAlive();
    f.parked = ai->IsStandLeashPetParkedByLeash();
    f.petAlive = pet && pet->IsAlive() && pet->IsInWorld();
    Unit* const victim = pet ? pet->GetVictim() : nullptr;
    f.hasVictim = victim != nullptr;
    // The player's own orders on the pet (attack, stay, a stance) yield the leash too, not only the owner's explicit attack target.
    f.playerOrdered = (victim && ai::StandPullPlayerOrdered(ai, victim)) || (pet && ai->PlayerPetOrdered(pet->GetGUID()));
    if (f.leashRead)
        f.ownerDistYd = ai::StandPullLeashDistance(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ(), leash.x, leash.y, leash.z);
    if (pet)
    {
        f.petDistYd = ai::StandPullLeashDistance(pet->GetPositionX(), pet->GetPositionY(), pet->GetPositionZ(), leash.x, leash.y, leash.z);
        f.petBesideOwner = pet->GetDistance(bot) <= ai::kStandPullPetBackYd;
    }
    if (victim)
        f.victimDistYd = ai::StandPullLeashDistance(victim->GetPositionX(), victim->GetPositionY(), victim->GetPositionZ(),
            leash.x, leash.y, leash.z);
    ai::StandLeashPetStay const verdict = ai::StandLeashPetStayJudge(leash, tankFighting, f);
    if (verdict == ai::StandLeashPetStay::None)
        return false;
    if (verdict == ai::StandLeashPetStay::Release)
    {
        ai->RestoreStandLeashPet();
        return true;
    }
    if (!pet)
        return false;
    bool const hadVictim = pet->GetVictim() != nullptr;
    CharmInfo* const charm = pet->GetCharmInfo();
    bool const cmdAttack = charm && charm->IsCommandAttack();
    if (ai::StandLeashPetShouldStopNow(verdict, pet->GetReactState() == REACT_PASSIVE, hadVictim))
        ai->ParkPetForStandLeash();
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = bot->GetGUID().GetCounter();
    auto const last = lastRecall.find(key);
    if (ai::StandLeashPetShouldThrottleFollow(verdict, hadVictim, cmdAttack, bot->IsMounted()) &&
        last != lastRecall.end() && now - last->second < throttleMs)
        return true;
    if (lastRecall.size() > 4096)
        lastRecall.clear();
    lastRecall[key] = now;
    uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(COMMAND_FOLLOW);
    tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());
    return true;
}

void ai::LedgeHoldNetPetRecall(PlayerbotAI* ai, Player* bot, Unit* pet, bool follow)
{
    if (!ai || !bot || !pet)
        return;
    pet->StopMoving();
    if (!follow)
    {
        // The walk to the owner would cross the line: the pet's attack ends, it holds here, and its own motion is cleared so
        // nothing walks it on.
        pet->AttackStop();
        pet->GetMotionMaster()->Clear();
        pet->GetMotionMaster()->MoveIdle();
        return;
    }
    // One follow command per pet per 2 s: the net may look every AI tick, and a recall that repeats gets no more than that.
    thread_local std::unordered_map<ObjectGuid, uint32> lastNetRecall;
    uint32 const now = WorldTimer::getMSTime();
    auto const last = lastNetRecall.find(pet->GetGUID());
    if (last != lastNetRecall.end() && now - last->second < 2000)
    {
        // A chase paths again on the target's next step: between two recalls it is ended, not only stopped, or the pet creeps over.
        if (pet->GetMotionMaster()->GetCurrentMovementGeneratorType() == CHASE_MOTION_TYPE || pet->GetVictim())
        {
            pet->AttackStop();
            pet->GetMotionMaster()->Clear();
            pet->GetMotionMaster()->MoveIdle();
        }
        return;
    }
    if (lastNetRecall.size() > 4096)
        lastNetRecall.clear();
    lastNetRecall[pet->GetGUID()] = now;
    if (pet != bot->GetPet())
    {
        // A guardian has no pet bar to order: the same end of its attack, and the walk back to the owner.
        pet->AttackStop();
        pet->GetMotionMaster()->Clear();
        pet->GetMotionMaster()->MoveFollow(bot, PET_FOLLOW_DIST, pet->GetFollowAngle());
        return;
    }
    // A pet ordered to stay keeps that order: the same stay ends its attack where it stands.
    bool const stays = pet->GetCharmInfo() && pet->GetCharmInfo()->HasStayCommand();
    uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(stays ? COMMAND_STAY : COMMAND_FOLLOW);
    tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());
}

void ai::StandLeashPetSupervise(PlayerbotAI* ai, Player* bot)
{
    constexpr uint32 kStandLeashPetRecallMs = 2000;
    thread_local std::unordered_map<uint64, uint32> lastRecall;
    // #1265 ledge hold v3: a pet with no floor under it (crossing the bridge) is neither stopped nor recalled: either would drop it
    // on the span. Only for a member the hold is armed for; everyone else takes the paths below as before.
    if (bot && bot->GetPet() && ai::LedgeHoldPetOnNoFloor(ai, bot, bot->GetPet()))
        return;
    if (StandLeashPetStayStep(ai, bot, lastRecall, kStandLeashPetRecallMs))
        return;
    Pet* const pet = bot ? bot->GetPet() : nullptr;
    if (!pet || !pet->IsAlive() || !pet->IsInWorld())
        return;
    // An explicit player order on this pet (attack, stay, a stance) is the player's until a follow order: the recall does not replace it.
    if (ai->PlayerPetOrdered(pet->GetGUID()))
        return;
    Unit* const victim = pet->GetVictim();
    // TortoiseBots.Run.RunnerGuard: a pet already on its way after a runner beside an idle pack is called back too.
    if (!victim || ai::StandPullPlayerOrdered(ai, victim) ||
        (!StandLeashPetHeld(ai, bot, victim) && !ai::RunnerGuardBeside(ai, bot, victim)))
        return;
    uint32 const now = WorldTimer::getMSTime();
    uint64 const key = bot->GetGUID().GetCounter();
    auto const last = lastRecall.find(key);
    if (last != lastRecall.end() && now - last->second < kStandLeashPetRecallMs)
        return;
    if (lastRecall.size() > 4096)
        lastRecall.clear();
    lastRecall[key] = now;
    pet->AttackStop();
    uint32 const command = (uint32(ACT_COMMAND) << 24) | uint32(COMMAND_FOLLOW);
    tbhost::pet::HandlePetAction(bot->GetSession(), pet->GetGUID(), command, ObjectGuid());
}

Unit* PetAttackAction::GetTarget()
{
    return PetAttackTarget(ai);
}

bool PetAttackAction::isUseful()
{
    Pet* pet = bot->GetPet();
    Unit* target = GetTarget();
    // #1265 ledge hold v3: a pet is not sent at a unit beyond the active row's ledge line (it ran after the hunter's own target over
    // the bridge and into the pit); the owner's explicit order is exempt inside the verdict.
    if (target && ai::LedgeHoldBeyondFor(ai, bot, target, "pet"))
        return false;
    return AttackAction::CanPetAttack(ai, pet, target);
}

bool SlowRunnerAction::Execute(Event& event)
{
    using TortoiseBots::RunnerWatch::RunnerNote;
    Unit* const target = ai::RunnerGuardSlowTarget(ai, bot);
    bool const observe = TortoiseBots::run::BotInLiveRun(bot);
    if (!target)
    {
        if (observe && event.getSource() == "runner to slow")
        {
            ObjectGuid const guid = event.getObject();
            char const* reason = "no target";
            if (Unit* const runner = ai->GetUnit(guid); runner && runner->IsAlive() && bot->IsInMap(runner))
            {
                if (bot->GetDistance(runner) > ai->GetRange("spell"))
                    reason = "out of range";
                else if (!bot->IsWithinLOSInMap(runner))
                    reason = "not in sight";
            }
            TortoiseBots::run::NoteRunnerGuard(bot, guid, RunnerNote::SlowRefused, 0, reason);
        }
        return false;
    }
    ObjectGuid const guid = target->GetGUID();
    auto const castNote = observe && !AttackersValue::IsRunningMob(target) ? RunnerNote::EarlySlow : RunnerNote::Slowed;
    uint32 castSpell = 0;
    std::string refusal;
    bool const slowed = ai::PickRunnerSlow([&](char const* spell)
    {
        bool const nova = std::strcmp(spell, "frost nova") == 0;
        if (nova && bot->GetDistance(target) > ai::kRunnerNovaRadiusYd)
            return false;
        uint32 const spellId = observe ? ai->PayableRank(AI_VALUE2(uint32, "spell id", spell)) : 0;
        bool const learned = spellId && ai->HasSpell(spellId);
        // Frost Nova goes out around the bot: only with the runner in it and no sheep or idle pack.
        if (nova && !ai::RunnerGuardNovaSafe(ai, bot))
        {
            if (learned && refusal.empty())
                refusal = "unsafe nova";
            return false;
        }
        auto const previous = ai->GetLastCastCheckFail();
        // A cast can refuse without setting a result. Preserve the last result for other callers.
        if (learned)
            ai->ClearLastCastCheckFail();
        bool const cast = ai->CanCastSpell(spell, target) && ai->CastSpell(spell, target);
        auto const failed = ai->GetLastCastCheckFail();
        if (learned && failed == SPELL_CAST_OK)
            ai->NoteCastCheckFail(previous);
        if (cast)
        {
            castSpell = spellId;
            return true;
        }
        if (learned && (refusal.empty() || std::strcmp(spell, "frostbolt") == 0))
        {
            if (failed == SPELL_FAILED_OUT_OF_RANGE)
                refusal = "out of range";
            else if (failed == SPELL_FAILED_LINE_OF_SIGHT)
                refusal = "not in sight";
            else if (failed == SPELL_FAILED_NOT_READY && !sServerFacade.IsSpellReady(bot, spellId))
                refusal = "cooldown";
            else if (failed != SPELL_CAST_OK)
                refusal = "spell cast result " + std::to_string(static_cast<unsigned>(failed));
            else
                refusal = "cast refused";
        }
        return false;
    }) != nullptr;
    if (observe)
    {
        if (slowed)
            TortoiseBots::run::NoteRunnerGuard(bot, guid, castNote, castSpell);
        else
            TortoiseBots::run::NoteRunnerGuard(bot, guid, RunnerNote::SlowRefused, 0,
                refusal.empty() ? "no eligible spell learned" : refusal);
    }
    return slowed;
}

bool PetAttackAction::Execute(Event& event)
{
    Pet* pet = bot->GetPet();
    Unit* target = GetTarget();
    if (!pet || !target)
        return false;

    if (pet->GetReactState() == REACT_PASSIVE && !ai->GetMaster() && !ai->IsCharmPetHoldActive() && !ai->IsStandLeashPetParked())
    {
        pet->SetReactState(REACT_DEFENSIVE);
    }

    if (!AttackAction::CanPetAttack(ai, pet, target))
        return false;

    constexpr uint32 PET_IMP = 416;
    constexpr uint32 PHASE_SHIFT = 4511;
    if (bot->GetClass() == CLASS_WARLOCK &&
        pet->GetEntry() == PET_IMP && pet->HasAura(PHASE_SHIFT))
    {
        pet->RemoveAurasDueToSpell(PHASE_SHIFT);
    }

    const ObjectGuid& petGuid = pet->GetGUID();
    const ObjectGuid targetGuid = target->GetGUID();
    const uint8 flag = ACT_COMMAND;
    const uint32 spellId = COMMAND_ATTACK;
    const uint32 command = (flag << 24) | spellId;

    tbhost::pet::HandlePetAction(bot->GetSession(), petGuid, command, targetGuid);
    return true;
}
