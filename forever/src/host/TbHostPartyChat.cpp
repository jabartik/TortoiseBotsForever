// Party chat lines: the host half. This file reads the game state and hands plain values to TbPartyChatPure.h, then
// sends one party-chat packet to the real players of the party.
//
// The rules that need the engine (healer and mana-user drink starts, the ready line, the raiser test) are checked on
// the world tick; the loot action asks SayPartyLine and Text for the loot/take lines. The tick's maps (s_bots/s_groups)
// are touched only by the tick; the actions reach the stateless helpers and the text table.
#include "host/TbHostPartyChat.h"
#include "host/TbPartyChatPure.h"
#include "host/TbH3.h"
#include "host/TbBackpackSlots.h"
#include "host/TbSpellHelpers.h"
#include "host/player/TbUpkeep.h"
#include "host/run/TbRunHooks.h"
#include "host/text/TbBotTexts.h"
#include "host/text/TbBotTextsPure.h"
#include "TbBotMgr.h"

#include "Bag.h"
#include "ChatPackets.h"
#include "Config.h"
#include "Group.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotAIStorage.h"
#include "ScriptMgr.h"
#include "SharedDefines.h"
#include "SpellAuras.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringConvert.h"
#include "World.h"
#include "WorldSession.h"

#include "playerbot/PlayerbotAI.h"
#include "playerbot/policy/item/ConjuredTradePolicy.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <list>
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace TortoiseBots
{
namespace partychat
{
namespace
{
std::int64_t constexpr kTickMs = 1000;
std::int64_t constexpr kStateIdleMs = 600000;
std::int64_t constexpr kMissingWaterRepeatMs = 600000;
std::uint8_t constexpr kStatePruneTicks = 60;

std::atomic<bool> s_enabled{false};
std::atomic<bool> s_leaveQuestItems{false};

struct BotState
{
    pure::BotLog log;
    bool wasDrinking = false;
    std::unordered_map<ObjectGuid, float> lastPlayerYd;
    std::int64_t touchedMs = 0;
};

struct GroupState
{
    pure::ReadyState ready;
    pure::DeathTracker deaths;
    pure::GroupLog said;
    std::int64_t touchedMs = 0;
};

std::unordered_map<ObjectGuid, BotState> s_bots;
std::unordered_map<ObjectGuid, GroupState> s_groups;
std::unordered_map<ObjectGuid, std::int64_t> s_missingWaterMs;

std::int64_t s_tickAccumMs = 0;
std::uint8_t s_tickCount = 0;

std::int64_t NowMs()
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

bool IsBotPlayer(Player* player)
{
    WorldSession* session = player ? player->GetSession() : nullptr;
    return session != nullptr && session->IsBot();
}

// A bot in the party that can conjure water for its owner with `.bot service <bot> conjure water`.
Player* PartyWaterMage(Group* group, Player* self)
{
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (!member || member == self || !member->IsInWorld() || !member->IsAlive() || !IsBotPlayer(member))
            continue;
        for (ai::ConjuredRankRow const& row : ai::kConjureWaterRanks)
            if (member->HasSpell(row.spellId))
                return member;
    }
    return nullptr;
}

static_assert(pure::kClassPaladin == CLASS_PALADIN && pure::kClassPriest == CLASS_PRIEST &&
    pure::kClassShaman == CLASS_SHAMAN && pure::kClassDruid == CLASS_DRUID,
    "RaiseSpellForClass class ids drifted from the core");

bool HasResurrectEffect(SpellInfo const* spell)
{
    if (!spell)
        return false;
    for (SpellEffectInfo const& effect : spell->GetEffects())
        if (effect.Effect == SPELL_EFFECT_RESURRECT || effect.Effect == SPELL_EFFECT_RESURRECT_NEW ||
            effect.Effect == SPELL_EFFECT_RESURRECT_WITH_AURA)
            return true;
    return false;
}

bool ItemCastsResurrection(ItemTemplate const* proto)
{
    if (!proto)
        return false;
    for (ItemEffectEntry const* effect : proto->Effects)
    {
        if (!effect || effect->SpellID <= 0)
            continue;
        if (effect->TriggerType != ITEM_SPELLTRIGGER_ON_USE && effect->TriggerType != ITEM_SPELLTRIGGER_ON_NO_DELAY_USE)
            continue;
        if (HasResurrectEffect(sSpellMgr->GetSpellInfo(uint32(effect->SpellID), DIFFICULTY_NONE)))
            return true;
    }
    return false;
}

bool CarriesResurrectItem(Player* member)
{
    if (!member)
        return false;
    for (std::uint8_t slot = EQUIPMENT_SLOT_START; slot < EQUIPMENT_SLOT_END; ++slot)
        if (Item* item = member->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (ItemCastsResurrection(item->GetTemplate()))
                return true;
    for (std::uint8_t slot = INVENTORY_SLOT_ITEM_START; slot < TortoiseBots::BackpackSlotEnd(member); ++slot)
        if (Item* item = member->GetItemByPos(INVENTORY_SLOT_BAG_0, slot))
            if (ItemCastsResurrection(item->GetTemplate()))
                return true;
    for (std::uint8_t bagSlot = INVENTORY_SLOT_BAG_START; bagSlot < INVENTORY_SLOT_BAG_END; ++bagSlot)
    {
        Bag* bag = member->GetBagByPos(bagSlot);
        if (!bag)
            continue;
        for (std::uint32_t slot = 0; slot < bag->GetBagSize(); ++slot)
            if (Item* item = bag->GetItemByPos(static_cast<std::uint8_t>(slot)))
                if (ItemCastsResurrection(item->GetTemplate()))
                    return true;
    }
    return false;
}

bool RealPlayerKnowsRaiseSpell(Player* member)
{
    char const* const wanted = pure::RaiseSpellForClass(member ? member->GetClass() : 0);
    if (!wanted)
        return false;
    for (auto const& [spellId, known] : member->GetSpellMap())
    {
        if (known.state == PLAYERSPELL_REMOVED || known.disabled)
            continue;
        SpellInfo const* spell = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
        if (!spell)
            continue;
        char const* const name = TbSpellHelpers::SpellName(spell);
        if (name && StringEqualI(name, wanted))
            return true;
    }
    return false;
}

// The raiser test of the party chat line: a bot asks its own spell book (h3::MemberKnowsOocResurrection, the
// release hold's test); a real player is asked by class and spell book here instead, because the legacy shared
// function counts every real player of any class as a raiser. An item that casts a resurrection (jumper cables)
// also counts for either.
bool MemberCanRaiseForChat(Player* member)
{
    if (!member || !member->IsAlive() || member->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION))
        return false;
    return MemberKnowsRaiseSpell(member) || CarriesResurrectItem(member);
}

std::uint8_t ManaPct(Player* player)
{
    if (!player)
        return 0;
    std::int32_t const fullMana = player->GetMaxPower(POWER_MANA);
    if (fullMana <= 0)
        return 0;
    std::int32_t const cur = std::max<std::int32_t>(0, player->GetPower(POWER_MANA));
    return static_cast<std::uint8_t>(std::min<std::int64_t>(100, std::int64_t(cur) * 100 / fullMana));
}

// The core's own food/drink test (PlayerbotAI::HasSeatedMeal): a standing-interrupt aura whose effect restores mana.
bool IsSeatedDrink(Player* player)
{
    if (!player)
        return false;
    for (auto const& applied : player->GetAppliedAuras())
    {
        Aura* aura = applied.second ? applied.second->GetBase() : nullptr;
        SpellInfo const* spell = aura ? aura->GetSpellInfo() : nullptr;
        if (!spell || !spell->HasAuraInterruptFlag(SpellAuraInterruptFlags::Standing))
            continue;
        for (SpellEffectInfo const& effect : spell->GetEffects())
        {
            if (effect.ApplyAuraName == SPELL_AURA_OBS_MOD_POWER || effect.ApplyAuraName == SPELL_AURA_MOD_POWER_REGEN)
                return true;
        }
    }
    return false;
}

bool AnyRealPlayerDrinkingBeside(Player* bot, std::vector<Player*> const& realPlayers)
{
    for (Player* player : realPlayers)
    {
        if (!player || !player->IsInWorld() || !player->IsAlive())
            continue;
        if (player->GetMapId() != bot->GetMapId() || player->GetInstanceId() != bot->GetInstanceId())
            continue;
        if (bot->GetDistance(player) > pure::kPlayerNearYd)
            continue;
        if (IsSeatedDrink(player))
            return true;
    }
    return false;
}

// Updates the last distance to each real player and says whether every one of them is far (> 30 yd) or moving away.
bool AllRealPlayersFarOrMovingAway(BotState& state, Player* bot, std::vector<Player*> const& realPlayers)
{
    if (realPlayers.empty())
        return false;
    bool all = true;
    std::unordered_set<ObjectGuid> seen;
    for (Player* player : realPlayers)
    {
        if (!player || !player->IsInWorld())
            continue;
        ObjectGuid const guid = player->GetGUID();
        seen.insert(guid);
        if (player->GetMapId() != bot->GetMapId() || player->GetInstanceId() != bot->GetInstanceId())
            continue;
        float const yd = bot->GetDistance(player);
        auto const it = state.lastPlayerYd.find(guid);
        bool const movingAway = it != state.lastPlayerYd.end() && player->isMoving() && yd > it->second + 0.25f;
        state.lastPlayerYd[guid] = yd;
        if (yd <= pure::kPlayerNearYd && !movingAway)
            all = false;
    }
    for (auto it = state.lastPlayerYd.begin(); it != state.lastPlayerYd.end();)
    {
        if (!seen.count(it->first))
            it = state.lastPlayerYd.erase(it);
        else
            ++it;
    }
    return all;
}

void ClearState()
{
    s_bots.clear();
    s_groups.clear();
    s_tickAccumMs = 0;
    s_tickCount = 0;
}

void ReportMissingWater(Player* member, PlayerbotAI* ai, pure::DrinkFacts const& facts,
    pure::GroupFacts const& groupFacts, std::int64_t nowMs)
{
    if (!facts.alive || !facts.usesMana || facts.inCombat || facts.drinkingNow || facts.manaPct >= 40 ||
        ai->HasCheat(BotCheatMask::item) || !pure::LineAllowed(groupFacts, pure::LineKind::MissingWater))
        return;

    ObjectGuid const guid = member->GetGUID();
    auto const last = s_missingWaterMs.find(guid);
    if (last != s_missingWaterMs.end() && nowMs - last->second < kMissingWaterRepeatMs)
        return;

    auto const& bots = BotMgr::Instance();
    Group* const group = member->GetGroup();
    if (!group || bots.IsPoolBot(guid) || !bots.IsOwnedBot(guid) || bots.IsBot(group->GetLeaderGUID()) ||
        !run::BotLedRunLeadOfParty(member).IsEmpty() || ai->IsGroupMemberNearInCombat())
        return;

    Player* const owner = ai->GetLiveMaster();
    auto const ownerBnet = bots.OwnerBnetOf(guid);
    if (!owner || !owner->IsInWorld() || owner->GetGroup() != group || IsBotPlayer(owner) ||
        !owner->GetSession() || !ownerBnet || ownerBnet != owner->GetSession()->GetBattlenetAccountId())
        return;

    if (!ai->GetAiObjectContext()->GetValue<std::list<Item*>>("inventory items", "drink")->Get().empty())
        return;

    bool const running = run::BotInRunningRun(member);
    bool const commands = sConfigMgr->GetBoolDefault("TortoiseBots.Player.Commands", true, true);
    std::string restock = running ? "Please trade me water after the run." : "Please trade me water.";
    if (!running && commands)
    {
        if (Player* const mage = PartyWaterMage(group, member))
            restock += " Or use .bot service " + mage->GetName() + " conjure water.";
    }
    if (!running && upkeep::IsEnabled() && commands)
        restock += " Or use .bot maintenance " + member->GetName() + " (only if the server owner enables maintenance).";

    if (SayPartyLine(member, pure::LineKind::MissingWater, "party_chat_missing_water",
            "I have no water. %restock", {{"%restock", restock}}))
        s_missingWaterMs[guid] = nowMs;
}

void ProcessGroup(Group* group, pure::GroupFacts const& groupFacts, std::int64_t nowMs)
{
    if (!group)
        return;
    std::vector<Player*> members;
    std::vector<Player*> realPlayers;
    std::unordered_map<std::uint64_t, Player*> byCounter;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (!member || !member->IsInWorld())
            continue;
        members.push_back(member);
        byCounter[member->GetGUID().GetCounter()] = member;
        if (!IsBotPlayer(member) && member->GetGroup() == group)
            realPlayers.push_back(member);
    }
    if (members.empty() || realPlayers.empty())
        return;

    GroupState& groupState = s_groups[group->GetGUID()];
    groupState.touchedMs = nowMs;

    // Rule 1 and rule 2's tracker: the healer and other mana users drinking, and the combat low-mana line.
    std::vector<Player*> asked = members;
    pure::OrderByNeed(asked, groupFacts, [](Player* member) { return ManaPct(member); });
    for (Player* member : asked)
    {
        if (!IsBotPlayer(member))
            continue;
        PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(member);
        if (!ai)
            continue;

        BotState& state = s_bots[member->GetGUID()];
        state.touchedMs = nowMs;

        pure::DrinkFacts facts;
        facts.alive = member->IsAlive();
        facts.usesMana = member->GetPowerType() == POWER_MANA && member->GetMaxPower(POWER_MANA) > 0;
        facts.healer = PlayerbotAI::IsHeal(member, true);
        facts.inCombat = member->IsInCombat();
        facts.drinkingNow = ai->HasSeatedMeal(true);
        facts.wasDrinking = state.wasDrinking;
        facts.playerDrinkingBeside = AnyRealPlayerDrinkingBeside(member, realPlayers);
        facts.playerFarOrMovingAway = AllRealPlayersFarOrMovingAway(state, member, realPlayers);
        facts.manaPct = ManaPct(member);

        ReportMissingWater(member, ai, facts, groupFacts, nowMs);
        pure::DrinkVerdict const verdict = pure::DecideDrink(facts, groupFacts, state.log, nowMs);
        if (verdict != pure::DrinkVerdict::None)
        {
            pure::LineKind const kind = pure::VerbalKind(verdict);
            std::uint64_t const speaker = member->GetGUID().GetCounter();
            if (!pure::GroupLineFree(groupState.said, kind, speaker, nowMs))
            {
                // Another healer has said it: stay quiet, but the group's "Ready." still waits for this one.
                if (kind == pure::LineKind::HealerDrink)
                    pure::NoteHealerSpoke(groupState.ready, speaker);
            }
            else
            {
                pure::Stamp(state.log, kind, nowMs);
                std::map<std::string, std::string> args;
                args["%mana"] = std::to_string(facts.manaPct) + "%";
                bool sent = false;
                if (kind == pure::LineKind::HealerDrink)
                {
                    sent = SayPartyLine(member, kind, "party_chat_drink", "Drinking, %mana mana, wait for me please.", args);
                    if (sent)
                        pure::NoteHealerSpoke(groupState.ready, speaker);
                }
                else if (kind == pure::LineKind::HealerOutOfMana)
                    sent = SayPartyLine(member, kind, "party_chat_healer_oom", "I am almost out of mana.");
                else if (kind == pure::LineKind::OtherManaDrink)
                    sent = SayPartyLine(member, kind, "party_chat_other_drink", "Drinking, %mana mana, wait for me please.", args);
                if (sent)
                    pure::NoteGroupLine(groupState.said, kind, speaker, nowMs);
            }
        }
        state.wasDrinking = facts.drinkingNow;
    }

    // Rule 3: a party member died. The raiser test needs the engine's spell book, class and bags, so it is only
    // evaluated when one of the members has just died.
    std::unordered_set<std::uint64_t> present;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
        present.insert(slot.guid.GetCounter());
    for (auto it = groupState.deaths.dead.begin(); it != groupState.deaths.dead.end();)
    {
        if (!present.count(*it))
            it = groupState.deaths.dead.erase(it);
        else
            ++it;
    }
    std::vector<std::uint64_t> newDeaths;
    for (Player* victim : members)
    {
        std::uint64_t const victimGuid = victim->GetGUID().GetCounter();
        if (groupState.deaths.NewDeath(victimGuid, victim->IsAlive()))
            newDeaths.push_back(victimGuid);
    }
    if (!newDeaths.empty())
    {
        std::vector<pure::DeathMember> deathFacts;
        deathFacts.reserve(members.size());
        for (Player* member : members)
        {
            pure::DeathMember fact;
            fact.guid = member->GetGUID().GetCounter();
            fact.bot = IsBotPlayer(member);
            fact.alive = member->IsAlive();
            fact.sameMap = true;
            fact.canRaise = MemberCanRaiseForChat(member);
            fact.healer = PlayerbotAI::IsHeal(member, true);
            deathFacts.push_back(fact);
        }
        // Same-map is relative to each victim; recompute inside the loop below.
        for (std::uint64_t const victimGuid : newDeaths)
        {
            auto const victimIt = byCounter.find(victimGuid);
            Player* victim = victimIt == byCounter.end() ? nullptr : victimIt->second;
            if (!victim)
                continue;
            for (pure::DeathMember& fact : deathFacts)
            {
                auto const memberIt = byCounter.find(fact.guid);
                Player* member = memberIt == byCounter.end() ? nullptr : memberIt->second;
                fact.sameMap = member && member->GetMapId() == victim->GetMapId() &&
                    member->GetInstanceId() == victim->GetInstanceId();
            }
            pure::DeathDecision const decision = pure::DecideDeath(groupFacts, deathFacts, victimGuid);
            if (decision.verdict == pure::DeathVerdict::None)
                continue;
            auto const speakerIt = byCounter.find(decision.speaker);
            Player* speaker = speakerIt == byCounter.end() ? nullptr : speakerIt->second;
            if (!speaker)
                continue;
            std::map<std::string, std::string> args;
            args["%name"] = victim->GetName();
            if (decision.verdict == pure::DeathVerdict::DownLine)
                SayPartyLine(speaker, pure::LineKind::DeathDown, "party_chat_death_down", "%name is down.", args);
            else
                SayPartyLine(speaker, pure::LineKind::DeathNobody, "party_chat_death_nobody",
                    "%name is down and nobody here can raise them.", args);
        }
    }

    // Rule 2: the last drinking healer who had spoken is over 80%: Ready.
    if (!groupState.ready.spoken.empty())
    {
        std::vector<pure::ReadyReading> readings;
        readings.reserve(groupState.ready.spoken.size());
        for (std::uint64_t guid : groupState.ready.spoken)
        {
            auto const it = byCounter.find(guid);
            Player* member = it == byCounter.end() ? nullptr : it->second;
            pure::ReadyReading reading;
            reading.guid = guid;
            reading.presentAlive = member && member->IsInWorld() && member->IsAlive();
            reading.manaPct = reading.presentAlive ? ManaPct(member) : 0;
            readings.push_back(reading);
        }
        std::uint64_t const speakerGuid = pure::ConsumeReady(groupState.ready, readings, groupState.said, nowMs);
        if (speakerGuid != 0)
        {
            auto const it = byCounter.find(speakerGuid);
            Player* speaker = it == byCounter.end() ? nullptr : it->second;
            if (speaker && SayPartyLine(speaker, pure::LineKind::HealerReady, "party_chat_ready", "Ready."))
                pure::NoteGroupLine(groupState.said, pure::LineKind::HealerReady, speakerGuid, nowMs);
        }
    }
}

void PruneState(std::int64_t nowMs)
{
    for (auto it = s_missingWaterMs.begin(); it != s_missingWaterMs.end();)
        if (nowMs - it->second >= kMissingWaterRepeatMs)
            it = s_missingWaterMs.erase(it);
        else
            ++it;
    for (auto it = s_bots.begin(); it != s_bots.end();)
    {
        if (nowMs - it->second.touchedMs > kStateIdleMs)
            it = s_bots.erase(it);
        else
            ++it;
    }
    for (auto it = s_groups.begin(); it != s_groups.end();)
    {
        if (nowMs - it->second.touchedMs > kStateIdleMs)
            it = s_groups.erase(it);
        else
            ++it;
    }
}

void Tick(std::int64_t nowMs)
{
    if (++s_tickCount >= kStatePruneTicks)
    {
        s_tickCount = 0;
        PruneState(nowMs);
    }
    std::unordered_set<ObjectGuid> visitedGroups;
    for (auto const& itr : sWorld->GetAllSessions())
    {
        WorldSession* session = itr.second;
        Player* player = session ? session->GetPlayer() : nullptr;
        if (!player || !player->IsInWorld() || session->IsBot())
            continue;
        Group* group = player->GetGroup();
        if (!group || !visitedGroups.insert(group->GetGUID()).second)
            continue;
        pure::GroupFacts const groupFacts = GroupFactsOf(group);
        if (!groupFacts.hasRealPlayer)
            continue;
        ProcessGroup(group, groupFacts, nowMs);
    }
}

class PartyChatWorldScript final : public WorldScript
{
public:
    PartyChatWorldScript() : WorldScript("tortoisebots_partychat_tick") { }

    void OnUpdate(std::uint32_t diff) override
    {
        if (!s_enabled)
            return;
        s_tickAccumMs += static_cast<std::int64_t>(diff);
        if (s_tickAccumMs < kTickMs)
            return;
        s_tickAccumMs %= kTickMs;
        Tick(NowMs());
    }
};
} // namespace

bool MemberKnowsRaiseSpell(Player* member)
{
    return !member->HasAuraType(SPELL_AURA_SPIRIT_OF_REDEMPTION) &&
        (IsBotPlayer(member) ? h3::MemberKnowsOocResurrection(member) : RealPlayerKnowsRaiseSpell(member));
}

void LoadConfig()
{
    bool const enabled = sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.Enable", false, true);
    s_enabled = enabled;
    s_leaveQuestItems = sConfigMgr->GetBoolDefault("TortoiseBots.PartyChat.LeaveQuestItems", false, true);
    if (!enabled)
        ClearState();
    TC_LOG_INFO("tortoisebots", "TortoiseBots: party chat {}", enabled ? "on" : "off");
}

void AddScripts()
{
    new PartyChatWorldScript();
}

bool LeavesQuestItems()
{
    return s_leaveQuestItems;
}

pure::GroupFacts GroupFactsOf(Group* group)
{
    pure::GroupFacts facts;
    if (!group)
        return facts;
    facts.raid = group->isRaidGroup();
    facts.members = group->GetMembersCount();
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (member && member->IsInWorld() && !IsBotPlayer(member))
        {
            facts.hasRealPlayer = true;
            break;
        }
    }
    return facts;
}

std::string Text(char const* key, char const* fallback, std::map<std::string, std::string> const& args)
{
    if (!s_enabled)
        return std::string();
    std::string text;
    if (key && *key)
        text = bottexts::GetModule(key, args);
    if (text.empty() && fallback && *fallback)
    {
        text = fallback;
        bottexts::ReplacePlaceholders(text, args);
    }
    return text;
}

bool SayPartyLine(Player* speaker, pure::LineKind kind, char const* key, char const* fallback,
    std::map<std::string, std::string> const& args)
{
    if (!s_enabled || !speaker || !speaker->IsInWorld())
        return false;
    Map* map = speaker->GetMap();
    if (!map || map->IsBattlegroundOrArena())
        return false;
    Group* group = speaker->GetGroup();
    if (!group)
        return false;
    pure::GroupFacts const groupFacts = GroupFactsOf(group);
    if (!pure::LineAllowed(groupFacts, kind))
        return false;
    std::string const text = Text(key, fallback, args);
    if (text.empty())
        return false;

    // The engine's own party-chat sender first; a host bot without an engine gets the same line through the core.
    if (PlayerbotAI* ai = PlayerbotAIStorage::Instance().GetAI(speaker))
        return ai->SayToParty(text);

    WorldPackets::Chat::Chat packet;
    packet.Initialize(CHAT_MSG_PARTY, LANG_UNIVERSAL, speaker, nullptr, text);
    WorldPacket const* data = packet.Write();
    bool sent = false;
    for (Group::MemberSlot const& slot : group->GetMemberSlots())
    {
        Player* member = ObjectAccessor::FindPlayer(slot.guid);
        if (!member || !member->IsInWorld() || IsBotPlayer(member) || member->GetGroup() != group)
            continue;
        member->SendDirectMessage(data);
        sent = true;
    }
    return sent;
}

} // namespace partychat
} // namespace TortoiseBots
