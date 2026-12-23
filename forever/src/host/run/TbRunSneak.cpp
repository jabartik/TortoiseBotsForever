// The `sneak` plan row's host side: see TbRunSneak.h. Built with TORTOISEBOTS_SLICE1 only.
#include "host/TbCoreGlue.h"
#include "host/run/TbRunSneak.h"

#if defined(TORTOISEBOTS_SLICE1) && TORTOISEBOTS_SLICE1

#include "host/run/TbRun.h"
#include "host/run/TbRunFacts.h"
#include "host/TbAutoHunterPet.h"
#include "host/run/TbRunGiveItems.h"
#include "host/TbUnitHelpers.h"

#include "PathGenerator.h"
#include "Creature.h"
#include "Item.h"
#include "ItemTemplate.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Pet.h"
#include "Player.h"
#include "Spell.h"
#include "SpellAuras.h"
#include "SpellHistory.h"
#include "SpellInfo.h"
#include "SmartEnum.h"
#include "SpellMgr.h"
#include "TemporarySummon.h"

#include "PlayerbotAIStorage.h"
#include "TbBotSession.h"
#include "host/TbItemCast.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "Group.h"
#include "ObjectMgr.h"
#include <list>
#include "runtime/DungeonRunPolicy.h"
#include "runtime/SneakRowPolicy.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

namespace TortoiseBots
{
namespace run
{
namespace sneakrow
{
namespace
{
// What the run lent each bot (DungeonRun::sneak::Owed): the `passive` strategy it added (a bot passive already keeps its own and lends
// nothing), the summon block and whether its pet was put away, with what is due back. Keyed by run leader, then bot: the run's own record,
// so a run that ends or pauses finds exactly what it has to give back, and an entry stays until the give-back has really worked.
using Lent = DungeonRun::sneak::Owed;

std::map<ObjectGuid, std::map<ObjectGuid, Lent>>& Ledger()
{
    static std::map<ObjectGuid, std::map<ObjectGuid, Lent>> ledger;
    return ledger;
}

PlayerbotAI* AiOf(Player* bot)
{
    PlayerbotAI* ai = bot ? PlayerbotAIStorage::Instance().GetAI(bot) : nullptr;
    return ai && ai->GetAiObjectContext() ? ai : nullptr;
}

bool Ready(Player* bot)
{
    return bot && bot->IsInWorld() && !bot->IsBeingTeleported() && bot->FindMap();
}

bool PassiveOn(PlayerbotAI* ai)
{
    return ai->HasStrategy("passive", BotState::BOT_STATE_REACTION) || ai->HasStrategy("passive", BotState::BOT_STATE_NON_COMBAT) ||
        ai->HasStrategy("passive", BotState::BOT_STATE_COMBAT);
}

void SetPassive(PlayerbotAI* ai, bool on)
{
    char const* const change = on ? "+passive" : "-passive";
    ai->ChangeStrategy(change, BotState::BOT_STATE_REACTION);
    ai->ChangeStrategy(change, BotState::BOT_STATE_NON_COMBAT);
    ai->ChangeStrategy(change, BotState::BOT_STATE_COMBAT);
}

// The `passive` strategy, lent (a bot that was passive already keeps its own), and the summon block. Passive alone is not enough: it
// vetoes the combat and non-combat engines only, not a reaction, a command's direct action or a cast already asked for.
void Quiet(PlayerbotAI* ai, Lent& lent)
{
    lent.duePassive = false;
    lent.duePet = false;    // away again: a give-back still pending from an earlier row is off
    lent.block = true;
    if (!PassiveOn(ai))
    {
        SetPassive(ai, true);
        lent.passive = true;
    }
}

// A bot in Stealth or Prowl leaves it: its stealth filter drops the walk order, and a stealthed walk is too slow for the
// potion to last. The passive just lent keeps it from going back in.
void LeaveStealth(Player* bot, PlayerbotAI* ai)
{
    bot->RemoveAurasByType(SPELL_AURA_MOD_STEALTH);
    ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_COMBAT);
    ai->ChangeStrategy("-stealthed", BotState::BOT_STATE_NON_COMBAT);
}

// A spell that puts a unit beside its caster: pets (call, revive, tame), demons, guardians, totems.
bool IsSummonSpell(SpellInfo const* info)
{
    return info && (info->HasEffect(SPELL_EFFECT_SUMMON) || info->HasEffect(SPELL_EFFECT_SUMMON_PET) ||
        info->HasEffect(SPELL_EFFECT_RESURRECT_PET) || info->HasEffect(SPELL_EFFECT_TAMECREATURE) ||
        info->HasEffect(SPELL_EFFECT_CREATE_TAMED_PET));
}

bool CastingSummon(Player* bot, CurrentSpellTypes slot)
{
    Spell* const spell = bot->GetCurrentSpell(slot);
    return spell && spell->getState() != SPELL_STATE_FINISHED && IsSummonSpell(spell->GetSpellInfo());
}

// A vanity pet: the core's creatures never start an attack on one (Creature::CanStartAttack), and it is a unit of its own, so its
// owner stays invisible. It is left alone.
bool IsCompanion(Unit const* unit)
{
    Creature const* const creature = unit->ToCreature();
    return creature && creature->GetCreatureType() == CREATURE_TYPE_NON_COMBAT_PET;
}

// What `bot` has out that would walk beside it visible (a pet, also one still loading, a guardian, a totem, a demon, a charmed
// creature), and one more for a summon it is casting.
uint32 SummonsOut(Player* bot)
{
    uint32 out = 0;
    for (Unit const* unit : bot->m_Controlled)
        if (unit && unit->IsAlive() && !IsCompanion(unit))
            ++out;
    if (CastingSummon(bot, CURRENT_GENERIC_SPELL) || CastingSummon(bot, CURRENT_CHANNELED_SPELL))
        ++out;
    return out;
}

// Everything `bot` has out or is summoning goes: the cast is interrupted, the pet is put away by the core's temporary unsummon (and
// comes back with Restore), its own guardians, totems and summoned demons are unsummoned for good. A creature it only charms is left
// (released it would attack): the policy's look still counts it and pauses.
void SendAway(Player* bot, PlayerbotAI* ai, Lent& lent)
{
    uint32 const out = SummonsOut(bot);
    if (ai && bot->IsMounted())
        ai->Unmount();      // first: the dismount calls the pet back
    for (CurrentSpellTypes const slot : { CURRENT_GENERIC_SPELL, CURRENT_CHANNELED_SPELL })
        if (CastingSummon(bot, slot))
            bot->InterruptSpell(slot);
    bool const hasPet = bot->GetPet() || !bot->GetPetGUID().IsEmpty();
    if (hasPet)
        bot->UnsummonPetTemporaryIfAny();
    if (hasPet || bot->GetTemporaryUnsummonedPetNumber() != 0)
        lent.pet = true;
    std::vector<Unit*> const controlled(bot->m_Controlled.begin(), bot->m_Controlled.end());
    for (Unit* unit : controlled)
        if (unit && unit->IsAlive() && !unit->IsPet() && unit->GetOwnerGUID() == bot->GetGUID() && !IsCompanion(unit))
            if (TempSummon* const summon = unit->ToTempSummon())
                summon->UnSummon();
    if (out)
        TC_LOG_INFO("tortoisebots", "sneak: sent away {} pet(s) or summon(s) of {}", out, bot->GetName());
}

// The item's first on-use spell, 0 when it has none.
uint32 UseSpellOf(Item* item)
{
    if (!item)
        return 0;
    for (ItemEffectEntry const* effect : item->GetEffects())
        if (effect->TriggerType == ITEM_SPELLTRIGGER_ON_USE && effect->SpellID > 0)
            return uint32(effect->SpellID);
    return 0;
}

uint32 UseSpellOfEntry(uint32 itemEntry)
{
    ItemTemplate const* proto = sObjectMgr->GetItemTemplate(itemEntry);
    if (!proto)
        return 0;
    for (ItemEffectEntry const* effect : proto->Effects)
        if (effect->TriggerType == ITEM_SPELLTRIGGER_ON_USE && effect->SpellID > 0)
            return uint32(effect->SpellID);
    return 0;
}

uint32 CooldownLeftMs(Player* bot, uint32 spellId, uint32 itemEntry)
{
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (!info || !bot->GetSpellHistory() || !bot->GetSpellHistory()->HasCooldown(info, itemEntry))
        return 0;
    // The item's category is not the spell's (potions share one): a mana potion keeps the invisibility potion from starting.
    uint32 category = 0;
    SpellHistory::GetCooldownDurations(info, itemEntry, nullptr, &category, nullptr);
    int64 left = bot->GetSpellHistory()->GetRemainingCooldown(info).count();
    if (category)
        left = std::max<int64>(left, bot->GetSpellHistory()->GetRemainingCategoryCooldown(category).count());
    return left > 0 ? uint32(left) : 1u;   // on cooldown with nothing readable left: not ready
}

uint32 AuraLeftMs(Player* bot, uint32 spellId)
{
    Aura const* aura = bot->GetAura(spellId);
    if (!aura)
        return 0;
    int32 const ms = aura->GetDuration();
    return ms > 0 ? uint32(ms) : 1u;       // a permanent or unread duration still counts as there
}

// Why the core would refuse this use right now (nullptr: it would not): a cast or channel under way, a stun, confuse,
// fear or charm, or the global cooldown. Asked of every drinker before the first one drinks.
char const* BusyWhy(Player* bot, uint32 spellId)
{
    if (bot->IsNonMeleeSpellCast(false, false, true))
        return "is casting";
    if (bot->HasUnitState(UNIT_STATE_STUNNED | UNIT_STATE_CONFUSED | UNIT_STATE_FLEEING) || bot->IsCharmed())
        return "is stunned, confused, feared or charmed";
    SpellInfo const* info = sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE);
    if (info && bot->GetSpellHistory()->HasGlobalCooldown(info))
        return "is on the global cooldown";
    return nullptr;
}

// Why the core did not take a use, in its own words, for the log: once per member while the row lends him anything.
void NoteRefusedUse(Lent& lent, Player* bot, PlayerbotAI* ai, uint32 itemEntry)
{
    if (lent.refusalLogged)
        return;
    lent.refusalLogged = true;
    SpellCastResult const result = ai->GetLastCastCheckFail();
    TC_LOG_INFO("tortoisebots", "sneak: the core did not start {}'s item {}: {} ({})", bot->GetName(), itemEntry, int32(result),
        result == SPELL_CAST_OK || !EnumUtils::IsValid(result) ? "no refusal reported" : EnumUtils::ToString(result).Constant);
}

Answer Refused(char const* code, std::string const& text)
{
    Answer a;
    a.code = code;
    a.text = text;
    return a;
}

std::string NameOf(Player* bot)
{
    return bot ? std::string(bot->GetName()) : std::string("a bot");
}

// One try at what is due back: its passive when the run lent it, its pet when the run put it away. Only a part that really came back is
// cleared: a bot that is teleporting or out of the world, or whose pet the core will not resummon yet (dead, mounted, in flight), stays in
// the ledger for the next pass (Retry).
void GiveBack(ObjectGuid botGuid, Lent& lent)
{
    Player* bot = ObjectAccessor::FindPlayer(botGuid);
    if (!Ready(bot))
        return;
    if (lent.duePassive && lent.passive)
        if (PlayerbotAI* ai = AiOf(bot))
        {
            SetPassive(ai, false);
            if (!PassiveOn(ai))
                lent.passive = false;
        }
    if (lent.duePet && lent.pet)
    {
        bot->ResummonPetTemporaryUnSummonedIfAny();
        if (bot->GetTemporaryUnsummonedPetNumber() == 0)
            lent.pet = false;
    }
    if (lent.starter && !lent.block && bot->IsAlive())
    {
        lent.starter = false;       // before the call: it asks HoldsStarterPet again
        autohunterpet::Sync(bot, "sneak row release");
    }
}

// Marks what is due for every entry of one leader and settles it; the leader's map goes once nothing is lent.
void Settle(std::map<ObjectGuid, std::map<ObjectGuid, Lent>>::iterator leader)
{
    DungeonRun::sneak::SettleOwed(leader->second, [](ObjectGuid bot, Lent& lent) { GiveBack(bot, lent); });
    if (leader->second.empty())
        Ledger().erase(leader);
}

// The length of the way `bot` will walk from where it stands to a point; < 0: no complete route.
float WayYd(Player* bot, float x, float y, float z)
{
    PathGenerator path(bot);
    if (!PathCalculateCompat(path, x, y, z, false))
        return -1.0f;
    if (PathTypeCompat(path) & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT | PATHFIND_NOT_USING_PATH))
        return -1.0f;
    G3D::Vector3 at(bot->GetPositionX(), bot->GetPositionY(), bot->GetPositionZ());
    float yd = 0.0f;
    for (G3D::Vector3 const& next : PathPointsCompat(path))
    {
        yd += (next - at).length();
        at = next;
    }
    return yd;
}

// The walker's spot: a small side step from the end point by its place in the group, so nobody stacks; the end point itself when that
// spot has no route or a much longer one (sneak::UseCentre).
WalkerPoint Destination(Player* bot, float x, float y, float z)
{
    static float const kSideYd[5][2] = { { 0.0f, 0.0f }, { 1.5f, 0.0f }, { -1.5f, 0.0f }, { 0.0f, 1.5f }, { 0.0f, -1.5f } };
    std::size_t index = 0;
    if (Group* group = bot->GetGroup())
        for (Group::MemberSlot const& slot : group->GetMemberSlots())
        {
            if (slot.guid == bot->GetGUID())
                break;
            ++index;
        }
    float const ownX = x + kSideYd[index % 5][0], ownY = y + kSideYd[index % 5][1];
    float const centre = WayYd(bot, x, y, z);
    float const own = WayYd(bot, ownX, ownY, z);
    if (DungeonRun::sneak::UseCentre(own, centre))
        return WalkerPoint{ x, y, z, centre };
    return WalkerPoint{ ownX, ownY, z, own };
}

// One read a bot, kept while it stands where it was read (the gather), read again every tick of the use order (just before the start).
struct Way
{
    std::size_t row = 0;
    float x = 0.0f, y = 0.0f, z = 0.0f;
    float endX = 0.0f, endY = 0.0f, endZ = 0.0f;    // the row's end point the spot was chosen for: a changed row is read again
    WalkerPoint to;
};

std::map<ObjectGuid, Way>& Ways()
{
    static std::map<ObjectGuid, Way> ways;
    return ways;
}

// The walk from the line's start to its end, and the hostiles whose waking reach comes within the margin of any point of it. False: not
// read (no complete way, or a part of it that cannot be scanned), which is never "clear".
bool ReadLine(Player* lead, ai::PlanStep const& start, ai::PlanStep const& end, uint32& near)
{
    PathGenerator path(lead);
    G3D::Vector3 const from(start.x, start.y, start.z), to(end.x, end.y, end.z);
    if (!PathCalculateCompat(path, from, to, false))
        return false;
    if (PathTypeCompat(path) & (PATHFIND_NOPATH | PATHFIND_INCOMPLETE | PATHFIND_SHORTCUT | PATHFIND_NOT_USING_PATH))
        return false;
    std::vector<DungeonRun::sneak::LinePoint> way{ { start.x, start.y, start.z } };
    for (G3D::Vector3 const& p : PathPointsCompat(path))
        way.push_back({ p.x, p.y, p.z });
    way.push_back({ end.x, end.y, end.z });
    std::map<uint64, DungeonRun::sneak::LinePack> packs;
    for (DungeonRun::sneak::LinePoint const& at : DungeonRun::sneak::LineSamples(way))
    {
        std::vector<RunnerPackFact> read;
        if (!ReadRunnerPacks(lead, ObjectGuid(), at.x, at.y, at.z, read))
            return false;
        for (RunnerPackFact const& pack : read)
            packs[pack.guid] = DungeonRun::sneak::LinePack{ pack.x, pack.y, pack.z, pack.reachYd };
    }
    std::vector<DungeonRun::sneak::LinePack> all;
    for (auto const& entry : packs)
        all.push_back(entry.second);
    near = DungeonRun::sneak::LineNear(way, all);
    return true;
}
}

Answer PetsAway(ObjectGuid leader, std::vector<Player*> const& bots)
{
    Answer out;
    // First nobody acts on his own any more, for the whole party, then the pets go: the other way round a hunter calls its pet back
    // between the two.
    for (Player* bot : bots)
        if (PlayerbotAI* const ai = Ready(bot) && bot->IsAlive() ? AiOf(bot) : nullptr)
        {
            Quiet(ai, Ledger()[leader][bot->GetGUID()]);
            LeaveStealth(bot, ai);
        }
    for (Player* bot : bots)
    {
        if (!Ready(bot) || !bot->IsAlive())
            continue;
        SendAway(bot, AiOf(bot), Ledger()[leader][bot->GetGUID()]);
        ++out.bots;
    }
    out.ok = true;
    return out;
}

Answer Drink(ObjectGuid leader, std::vector<Player*> const& bots, uint32 itemEntry)
{
    uint32 const spellId = UseSpellOfEntry(itemEntry);
    if (!spellId)
        return Refused("failed", "Item " + std::to_string(itemEntry) + " has no on-use effect.");
    // Everybody is checked before anybody drinks: one bot that cannot leaves the others visible, and that is the whole row's failure.
    // A second round (the resend, or a new try) leaves a member that is still invisible long enough alone: its potion is on cooldown by now.
    std::vector<Player*> drinkers;
    for (Player* bot : bots)
        if (!Ready(bot) || DungeonRun::sneak::NeedsDrink(AuraLeftMs(bot, spellId), CooldownLeftMs(bot, spellId, itemEntry)))
            drinkers.push_back(bot);
    for (Player* bot : drinkers)
    {
        if (!Ready(bot) || !bot->IsAlive() || bot->IsInFlight())
            return Refused("unavailable", NameOf(bot) + " is dead, in flight or not in the world.");
        if (!bot->GetItemByEntry(itemEntry, ItemSearchLocation::Inventory))
            return Refused("no-item", NameOf(bot) + " no longer carries item " + std::to_string(itemEntry) + ".");
        if (uint32 const left = CooldownLeftMs(bot, spellId, itemEntry))
            return Refused("cooldown", NameOf(bot) + "'s item " + std::to_string(itemEntry) + " has " + std::to_string((left + 999u) / 1000u) + " s of cooldown left.");
        if (!AiOf(bot) || !dynamic_cast<TortoiseBots::BotSession*>(bot->GetSession()))
            return Refused("unavailable", NameOf(bot) + " has no module session.");
        if (char const* const why = BusyWhy(bot, spellId))
            return Refused("busy", NameOf(bot) + " " + why + ".");
    }
    Answer out;
    // Everybody is quiet, the ones that keep their invisibility too.
    for (Player* bot : bots)
        if (PlayerbotAI* const ai = Ready(bot) ? AiOf(bot) : nullptr)
            Quiet(ai, Ledger()[leader][bot->GetGUID()]);
    for (Player* bot : drinkers)
    {
        PlayerbotAI* const ai = AiOf(bot);
        if (bot->IsMounted())
            ai->Unmount();
        // The run's lent stack is drunk before a stack of the bot's own.
        Item* const lentStack = LentItemOf(bot, itemEntry);
        Item* const item = lentStack ? lentStack : bot->GetItemByEntry(itemEntry, ItemSearchLocation::Inventory);
        auto* const session = dynamic_cast<TortoiseBots::BotSession*>(bot->GetSession());
        tbhost::itemcast::ItemSpellUse used;
        ai->ClearLastCastCheckFail();   // the use below notes the core's refusal of it, if it gets one
        {
            TortoiseBots::BotSession::EngineTickScope tick(session);
            used = tbhost::itemcast::CastItemSpell(ai, bot, spellId, itemEntry, 0, item, nullptr, nullptr, nullptr, false);
        }
        if (!used.cast)
            NoteRefusedUse(Ledger()[leader][bot->GetGUID()], bot, ai, itemEntry);
        if (!used.cast && CooldownLeftMs(bot, spellId, itemEntry))
            return Refused("cooldown", NameOf(bot) + "'s item " + std::to_string(itemEntry) + " went on cooldown before its use.");
        if (!used.cast)
            return Refused("failed", NameOf(bot) + ": the core did not start the item's use.");
        ++out.bots;
    }
    out.ok = true;
    return out;
}

Answer QuietOff(ObjectGuid leader)
{
    Answer out;
    auto found = Ledger().find(leader);
    if (found != Ledger().end())
    {
        for (auto& entry : found->second)
        {
            entry.second.duePassive = true;
            ++out.bots;
        }
        Settle(found);
    }
    out.ok = true;
    return out;
}

Answer End(ObjectGuid leader)
{
    Answer out;
    auto found = Ledger().find(leader);
    if (found != Ledger().end())
        out.bots = uint32(found->second.size());
    Restore(leader);
    out.ok = true;
    return out;
}

void Restore(ObjectGuid leader)
{
    auto found = Ledger().find(leader);
    if (found == Ledger().end())
        return;
    for (auto& entry : found->second)
        entry.second.duePassive = entry.second.duePet = true;
    Settle(found);
}

void RestoreBot(ObjectGuid leader, ObjectGuid bot)
{
    auto found = Ledger().find(leader);
    if (found == Ledger().end())
        return;
    auto entry = found->second.find(bot);
    if (entry == found->second.end())
        return;
    entry->second.duePassive = entry->second.duePet = true;
    Settle(found);
}

void RestoreLeaving(ObjectGuid bot)
{
    for (auto it = Ledger().begin(); it != Ledger().end();)
    {
        auto const leader = it++;       // RestoreBot may drop the leader's map
        if (leader->second.count(bot))
            RestoreBot(leader->first, bot);
    }
}

bool BlocksSummon(PlayerbotAI* ai, std::uint32_t spellId)
{
    if (Ledger().empty() || !ai || !ai->GetBot())
        return false;
    ObjectGuid const bot = ai->GetBot()->GetGUID();
    for (auto const& leader : Ledger())
    {
        auto const entry = leader.second.find(bot);
        if (entry != leader.second.end() && entry->second.block)
            return IsSummonSpell(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE));
    }
    return false;
}

bool HoldsStarterPet(Player* bot)
{
    if (!bot)
        return false;
    for (auto& leader : Ledger())
    {
        auto const entry = leader.second.find(bot->GetGUID());
        if (entry != leader.second.end() && entry->second.block)
        {
            entry->second.starter = true;
            return true;
        }
    }
    return false;
}

bool ItemUseSummons(std::uint32_t itemEntry)
{
    uint32 const spellId = UseSpellOfEntry(itemEntry);
    return spellId && IsSummonSpell(sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE));
}

WalkerPoint WalkerPointOf(Player* bot, float x, float y, float z, size_t row, bool again)
{
    Way& way = Ways()[bot->GetGUID()];
    float const botX = bot->GetPositionX(), botY = bot->GetPositionY(), botZ = bot->GetPositionZ();
    float const dx = botX - way.x, dy = botY - way.y, dz = botZ - way.z;
    float const ex = x - way.endX, ey = y - way.endY, ez = z - way.endZ;
    if (again || way.row != row || way.to.yd < 0.0f || dx * dx + dy * dy + dz * dz > 4.0f || ex * ex + ey * ey + ez * ez > 0.25f)
        way = Way{ row, botX, botY, botZ, x, y, z, Destination(bot, x, y, z) };
    return way.to;
}

void ForgetWays()
{
    Ways().clear();
}

void Retry()
{
    for (auto it = Ledger().begin(); it != Ledger().end();)
        Settle(it++);    // settles only what is marked due; the iterator moves on before the map may drop the leader
}

bool Holds(ObjectGuid leader)
{
    auto found = Ledger().find(leader);
    return found != Ledger().end() && !found->second.empty();
}

void ReadFacts(RunRec& rec, Player* lead, DungeonRun::Facts& f)
{
    ai::DungeonPlan const* plan = rec.run.plan;
    if (!plan || !lead || rec.run.step >= plan->steps.size() || rec.run.step == 0)
        return;
    ai::PlanStep const& row = plan->steps[rec.run.step];
    if (row.kind != ai::PlanStepKind::Sneak)
        return;
    ai::PlanStep const& start = plan->steps[rec.run.step - 1];
    Map* const map = lead->FindMap();
    if (!map || !lead->IsInWorld())
        return;
    // "Clear" is decided once, as the row starts: the whole walking line, not only its start.
    if (rec.run.sneakState.row != rec.run.step || rec.run.sneakState.phase == DungeonRun::sneak::Phase::Off)
    {
        uint32 near = 0;
        if (ReadLine(lead, start, row, near))
        {
            f.sneakRead = true;
            f.sneakNear = near;
        }
    }
    uint32 const spellId = UseSpellOfEntry(row.item);
    if (SpellInfo const* info = spellId ? sSpellMgr->GetSpellInfo(spellId, DIFFICULTY_NONE) : nullptr)
        f.sneakAuraMaxMs = info->GetMaxDuration() > 0 ? uint32(info->GetMaxDuration()) : 0;
    bool const starting = rec.run.sneakState.phase == DungeonRun::sneak::Phase::Drink;
    for (DungeonRun::MemberFact& m : f.members)
    {
        Player* bot = nullptr;
        if (Group* group = lead->GetGroup())
            for (Group::MemberSlot const& slot : group->GetMemberSlots())
                if (slot.name == m.name)
                {
                    bot = ObjectAccessor::FindPlayer(slot.guid);
                    break;
                }
        if (!Ready(bot))
            continue;
        if (rec.run.sneakState.phase != DungeonRun::sneak::Phase::Walk)   // nothing asks for a way once they walk
            m.sneakWayYd = WalkerPointOf(bot, row.x, row.y, row.z, rec.run.step, starting).yd;
        m.sneakPets = SummonsOut(bot);
        m.sneakHasItem = bot->GetItemByEntry(row.item, ItemSearchLocation::Inventory) != nullptr;
        if (!m.sneakHasItem)
        {
            ItemPosCountVec dest;
            m.sneakBagsFull = bot->CanStoreNewItem(INVENTORY_SLOT_BAG_0, NULL_SLOT, dest, row.item, 1) != EQUIP_ERR_OK;
        }
        if (spellId)
        {
            m.sneakCdMs = CooldownLeftMs(bot, spellId, row.item);
            m.sneakAuraMs = AuraLeftMs(bot, spellId);
        }
    }
}
}
}
}

#else

namespace TortoiseBots
{
namespace run
{
namespace sneakrow
{
Answer PetsAway(ObjectGuid, std::vector<Player*> const&) { return Answer(); }
bool BlocksSummon(PlayerbotAI*, std::uint32_t) { return false; }
bool HoldsStarterPet(Player*) { return false; }
bool ItemUseSummons(std::uint32_t) { return false; }
Answer Drink(ObjectGuid, std::vector<Player*> const&, uint32) { return Answer(); }
Answer QuietOff(ObjectGuid) { return Answer(); }
Answer End(ObjectGuid) { return Answer(); }
void Restore(ObjectGuid) {}
void Retry() {}
void ForgetWays() {}
WalkerPoint WalkerPointOf(Player*, float, float, float, size_t, bool) { return WalkerPoint(); }
void RestoreLeaving(ObjectGuid) {}
void RestoreBot(ObjectGuid, ObjectGuid) {}
void ReadFacts(RunRec&, Player*, DungeonRun::Facts&) {}
bool Holds(ObjectGuid) { return false; }
}
}
}

#endif
