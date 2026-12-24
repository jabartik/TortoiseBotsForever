
#include "playerbot/playerbot.h"
#include "SpellIdValue.h"

#include <algorithm>
#include "playerbot/PlayerbotAIConfig.h"
#include "playerbot/ServerFacade.h"
#include "playerbot/SpellPickPolicy.h"
#include "host/TbGridHelpers.h"
#include "host/TbSpellChains.h"
#include "host/TbSpellHelpers.h"

using namespace ai;

SpellIdValue::SpellIdValue(PlayerbotAI* ai) : CalculatedValue<uint32>(ai, "spell id", 10), Qualified()
{
}

uint32 SpellIdValue::Calculate()
{
    std::string namepart = qualifier;
    ItemIds itemIds = ChatHelper::parseItems(namepart);

    PlayerbotChatHandler handler(bot);
    uint32 extractedSpellId = handler.extractSpellId(namepart);
    if (extractedSpellId)
    {
        SpellInfo const* pSpellInfo = sSpellMgr->GetSpellInfo(extractedSpellId, DIFFICULTY_NONE);
        if (pSpellInfo) namepart = TbSpellHelpers::SpellName(pSpellInfo);
    }
    // "cast bane of agony" finds the spell too: the lookup below knows it by its Classic name (TbSpellAliasPure.h).
    namepart = TbSpellHelpers::ClassicSpellAlias(namepart);

    std::vector<uint32> ids = chat->SpellIds(namepart);
    int loc = bot->GetSession()->GetSessionDbcLocale();
    // The index (ChatHelper::PopulateSpellNameList) holds every spell's enUS name as written and lower-cased. The walk
    // below compares names without case, so for an enUS bot a lower-cased lookup finds the same spells, and a name the
    // index lacks matches no spell at all: no book walk (a racial the bot's race never learns, a name this game does not
    // have, like "mana tap", walked the whole book of every bot every 10 s). An item name still walks: it matches by
    // the created item, not by name.
    if (ids.empty() && itemIds.empty() && loc == LOCALE_enUS)
    {
        std::string lowerName = namepart;
        strToLower(lowerName);
        ids = chat->SpellIds(lowerName);
        if (ids.empty())
            return 0;
    }

    char firstSymbol = 'x';
    int spellLength = 0;
    std::wstring wnamepart;

    if (ids.empty())
    {
        //sLog.outError("Please add spell %s to spell list", namepart.c_str());
        if (!Utf8toWStr(namepart, wnamepart))
            return 0;

        wstrToLower(wnamepart);
        firstSymbol = tolower(namepart[0]);
        spellLength = wnamepart.length();
    }


    std::set<uint32> spellIds;
    // One known spell of the book: the same checks whichever way the book is walked (the result is a set, so the
    // walk order does not matter).
    auto const consider = [&](uint32 spellId, PlayerSpell const& known)
    {
        if (known.state == PLAYERSPELL_REMOVED || known.disabled)
            return;

        SpellInfo const* pSpellInfo = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!pSpellInfo || pSpellInfo->IsPassive())
            return;

        if (!pSpellInfo->GetEffects().empty() && pSpellInfo->GetEffects()[0].Effect == SPELL_EFFECT_LEARN_SPELL)
            return;

        bool useByItem = false;
        for (size_t i = 0, n = std::min<size_t>(3, pSpellInfo->GetEffects().size()); i < n; ++i)
        {
            SpellEffectInfo const& eff = pSpellInfo->GetEffects()[i];
            if (eff.Effect == SPELL_EFFECT_CREATE_ITEM && itemIds.find(eff.ItemType) != itemIds.end())
            {
                useByItem = true;
                break;
            }
        }

        if (ids.empty())
        {
            std::string const spellName = TbSpellHelpers::SpellName(pSpellInfo, LocaleConstant(loc));
            if (!useByItem && (spellName.empty() || tolower(spellName[0]) != firstSymbol || spellName.size() != spellLength || !Utf8FitTo(spellName.c_str(), wnamepart)))
                return;
        }

        spellIds.insert(spellId);
    };
    PlayerSpellMap const& book = bot->GetSpellMap();
    if (!ids.empty())
    {
        // The name is in the spell index: look its few ids up in the book instead of walking the whole book.
        for (uint32 const spellId : ids)
            if (PlayerSpellMap::const_iterator itr = book.find(spellId); itr != book.end())
                consider(itr->first, itr->second);
    }
    else
    {
        for (PlayerSpellMap::const_iterator itr = book.begin(); itr != book.end(); ++itr)
            consider(itr->first, itr->second);
    }

    Pet* pet = bot->GetPet();
    if (spellIds.empty() && pet)
    {
        for (uint32 const spellId : TortoiseBots::units::PetSpellIds(pet))
        {
            if (!ids.empty())
            {
                if (std::find(ids.begin(), ids.end(), spellId) == ids.end())
                    continue;
            }

            SpellInfo const* pSpellInfo = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
            if (!pSpellInfo)
                continue;

            if (!pSpellInfo->GetEffects().empty() && pSpellInfo->GetEffects()[0].Effect == SPELL_EFFECT_LEARN_SPELL)
                continue;

            if (ids.empty())
            {
                std::string const spellName = TbSpellHelpers::SpellName(pSpellInfo, LocaleConstant(loc));
                if (spellName.empty() || tolower(spellName[0]) != firstSymbol || spellName.size() != spellLength || !Utf8FitTo(spellName.c_str(), wnamepart))
                    continue;
            }

            spellIds.insert(spellId);
        }
    }

    if (spellIds.empty()) return 0;

    int saveMana = (int) round(AI_VALUE(double, "mana save level"));
    int rank = 1;
    int highestSpellId = 0;
    int lowestSpellId = 0;

    if (saveMana <= 1)
    {
        // One candidate per same-named spell the bot knows; PickCastSpellId
        // keeps a same-named rank-less proc from shadowing the ranked line.
        std::vector<KnownSpellRank> candidates;
        candidates.reserve(spellIds.size());
        for (std::set<uint32>::reverse_iterator itr = spellIds.rbegin(); itr != spellIds.rend(); ++itr)
        {
            if (!sSpellMgr->GetSpellInfo(*itr, DIFFICULTY_NONE))
                continue;

            candidates.push_back({ *itr, TortoiseBots::spells::RankOf(*itr) });
        }

        return PickCastSpellId(candidates);
    }

    for (std::set<uint32>::reverse_iterator i = spellIds.rbegin(); i != spellIds.rend(); ++i)
    {
        if (!highestSpellId) highestSpellId = *i;
        if (TortoiseBots::spells::IsHigherRank(*i, highestSpellId)) highestSpellId = *i;
        if (saveMana == rank) return *i;
        lowestSpellId = *i;
        rank++;
    }

    return lowestSpellId;
}
