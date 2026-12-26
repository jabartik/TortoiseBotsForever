#include "playerbot/playerbot.h"
#include "host/TbBotSay.h"
#include "host/TbBotSayPure.h"
#include "SayAction.h"

#include "Item.h"

using namespace ai;
namespace pure = TortoiseBots::botsay::pure;

namespace
{
uint32 RangedSubclass(Item const* ranged)
{
    ItemTemplate const* weapon = ranged ? ranged->GetTemplate() : nullptr;
    return weapon && weapon->GetClass() == ITEM_CLASS_WEAPON ? weapon->GetSubClass() : kRangedSubNone;
}

pure::AmmoWarning ReadAmmoWarning(AiObjectContext* context, Item const* ranged, pure::SayKind kind, bool grouped)
{
    uint32 const subclass = RangedSubclass(ranged);
    if (!pure::AmmoWord(subclass))
        return pure::AmmoWarning::None;

    uint32 const rounds = AI_VALUE2(uint32, "item count", "ammo");
    auto* value = context->GetValue<pure::AmmoWarningState>("ammo warning");
    auto state = value->Get();
    pure::ObserveAmmo(state, subclass, rounds);
    value->Set(state);
    return pure::PendingAmmoWarning(state, kind, rounds, grouped);
}
}

bool SayAction::Execute(Event& /*event*/)
{
    if (qualifier.empty() || !tbhost::botsay::Enabled())
        return false;

    Item const* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    auto const* row = pure::FindKind(qualifier);
    auto step = pure::AmmoWarning::None;
    if (row && pure::IsAmmoCall(row->kind))
    {
        if (!bot->IsAlive() || !CanSpeak())
            return false;
        step = ReadAmmoWarning(context, ranged, row->kind, bot->GetGroup());
        if (step == pure::AmmoWarning::None)
            return false;
    }

    uint32 const subclass = RangedSubclass(ranged);
    std::string text = tbhost::botsay::Line(qualifier, urand(0, 15), subclass);
    if (text.empty() || !ai->Say(text))
        return false;

    SET_AI_VALUE(time_t, "last said", time(nullptr));
    if (step != pure::AmmoWarning::None)
    {
        auto* value = context->GetValue<pure::AmmoWarningState>("ammo warning");
        auto state = value->Get();
        pure::MarkAmmoWarningSaid(state, step);
        value->Set(state);
    }
    return true;
}

bool SayAction::isUseful()
{
    if (qualifier.empty() || !tbhost::botsay::Enabled())
        return false;
    if (!CanSpeak())
        return false;
    auto const* row = pure::FindKind(qualifier);
    if (row && pure::IsAmmoCall(row->kind))
    {
        if (!bot->IsAlive())
            return false;
        Item const* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
        return ReadAmmoWarning(context, ranged, row->kind, bot->GetGroup()) != pure::AmmoWarning::None;
    }
    return true;
}

bool SayAction::CanSpeak()
{
    if (!ai->AllowActivity())
        return false;
    if (ai->HasStrategy("silent", BotState::BOT_STATE_NON_COMBAT))
        return false;
    return TortoiseBots::botsay::pure::MaySay(AI_VALUE(time_t, "last said"), time(nullptr));
}

bool AmmoWarningEmptyTrigger::IsActive()
{
    if (!tbhost::botsay::Enabled() || !bot->IsAlive())
        return false;
    Item const* ranged = bot->GetItemByPos(INVENTORY_SLOT_BAG_0, EQUIPMENT_SLOT_RANGED);
    return ReadAmmoWarning(context, ranged, pure::SayKind::NoAmmo, bot->GetGroup()) == pure::AmmoWarning::Empty;
}

namespace
{
// The command's own stamp ("manual time" under its own name), never the say rows' "last said".
char const* const kSayItStamp = "say it said";
}

bool SayItAction::Execute(Event& /*event*/)
{
    // Re-checked here too: `do say it` runs the action directly, past isUseful.
    if (!tbhost::botsay::Enabled() || !bot->IsAlive())
        return false;
    ai::Value<time_t>* stamp = context->GetValue<time_t>("manual time", kSayItStamp);
    time_t const now = time(nullptr);
    if (!TortoiseBots::botsay::pure::MaySay(stamp->Get() ? stamp->Get() : -1, now,
            TortoiseBots::botsay::pure::kSayItCooldownSeconds))
        return false;
    std::string const text = tbhost::botsay::SayItLine();
    if (text.empty() || !ai->Say(text))
        return false;
    stamp->Set(now);
    return true;
}

bool SayItAction::isUseful()
{
    if (!tbhost::botsay::Enabled() || !bot->IsAlive())
        return false;
    time_t const lastSaid = context->GetValue<time_t>("manual time", kSayItStamp)->Get();
    return TortoiseBots::botsay::pure::MaySay(lastSaid ? lastSaid : -1, time(nullptr),
        TortoiseBots::botsay::pure::kSayItCooldownSeconds);
}

bool SpeakAction::Execute(Event& event)
{
    bool botsTalkLikePlayers = true;

    std::string text = event.GetParam();
    if (text.find("/y ") == 0)
        ai->Yell(text.substr(3), botsTalkLikePlayers);
    else if (text.find("/p ") == 0)
        ai->SayToParty(text.substr(3), botsTalkLikePlayers);
    else if (text.find("/r ") == 0)
        ai->SayToRaid(text.substr(3));
    else if (text.find("/g ") == 0)
        ai->SayToGuild(text.substr(3), botsTalkLikePlayers);
    else if (text.find("/s ") == 0)
        ai->Say(text.substr(3), botsTalkLikePlayers);
    else if (text.find("/1 ") == 0)
        ai->SayToGeneral(text.substr(3));
    else if (text.find("/2 ") == 0)
        ai->SayToTrade(text.substr(3));
    else if (text.find("/3 ") == 0)
        ai->SayToLocalDefense(text.substr(3));
    else if (text.find("/4 ") == 0)
        ai->SayToLFG(text.substr(3));
    else
        ai->Say(text, botsTalkLikePlayers);

    return true;
}
