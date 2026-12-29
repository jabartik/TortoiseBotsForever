
#include "playerbot/playerbot.h"
#include "ResetAiAction.h"
#include "playerbot/PlayerbotDbStore.h"
#include "host/TbQuestLogHelpers.h"
#include "host/TbSavedCharKey.h"

using namespace ai;

// Defined in Helpers.cpp.
std::string& trim(std::string& s);

bool ResetAiAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (fullReset && !TortoiseBots::charrows::SavedKey(ai->GetBot()->GetGUID().GetCounter()))
        return false;
    ResetValues();
    ResetStrategies();

    if (fullReset)
    {
        ai->TellError(requester, "AI was reset to defaults");
    }

    return true;
}

void ResetAiAction::ResetStrategies()
{
    bool loadStrats = !fullReset;

    ai->ResetStrategies(loadStrats);

    if (fullReset)
        sPlayerbotDbStore.SaveExplicit(ai);
}

void ResetAiAction::ResetValues()
{
    uint64 guid = ai->GetBot()->GetGUID().GetCounter();

    auto results = DbStoreQueryValuesCompat(guid);
    if (results)
    {
        std::list<std::string> values;
        do
        {
            Field* fields = results->Fetch();
            std::string val = fields[0].GetString();

            std::vector<std::string> parts = split(val, '>');
            if (parts.size() != 2) continue;

            std::string name = parts[0];
            std::string text = parts[1];

            UntypedValue* value = context->GetUntypedValue(name);
            if (!value) continue;

            if (fullReset)
                value->Reset();
            else
                value->Load(text);

        } while (results->NextRow());

        if (fullReset)
            DbStoreDeleteValuesCompat(guid);
    }
}

bool SaveAiAction::Execute(Event& event)
{
   if (!TortoiseBots::charrows::SavedKey(ai->GetBot()->GetGUID().GetCounter()))
      return false;
   std::string preset = event.GetParam();
   trim(preset);

   if (preset.empty())
   {
      preset = getQualifier();
      trim(preset);
   }

   sPlayerbotDbStore.SaveExplicit(ai, preset);

   if (Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster())
   {
      ai->TellError(requester, "Strategies saved");
   }

   return true;
}

bool LoadAiAction::Execute(Event& event)
{
   if (!TortoiseBots::charrows::SavedKey(ai->GetBot()->GetGUID().GetCounter()))
      return false;
   std::string preset = event.GetParam();
   trim(preset);

   if (preset.empty())
   {
      preset = getQualifier();
      trim(preset);
   }

   sPlayerbotDbStore.Load(ai, preset);

   if (Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster())
   {
      ai->TellError(requester, "Strategies loaded");
   }

   return true;
}

bool ListAiAction::Execute(Event& event)
{
   if (Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster())
   {
      uint64 guid = ai->GetBot()->GetGUID().GetCounter();

      ai->TellError(requester, "### PRESETS AVAILABLE ###");

      auto results = DbStoreQueryPresetsCompat(guid);
      if (results)
      {
         std::list<std::string> values;
         do
         {
            Field* fields = results->Fetch();
            std::string val = fields[0].GetString();
            ai->TellError(requester, val.empty() ? "(default)" : val.c_str());

         } while (results->NextRow());
      }
   }

   return true;
}

bool ResetStratsAction::Execute(Event& event)
{
    if (fullReset && !TortoiseBots::charrows::SavedKey(ai->GetBot()->GetGUID().GetCounter()))
        return false;
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    ResetStrategies();

    if (fullReset)
    {
        ai->TellError(requester, "Strategies reset to defaults");
    }

    return true;
}

bool ResetValuesAction::Execute(Event& event)
{
    if (fullReset && !TortoiseBots::charrows::SavedKey(ai->GetBot()->GetGUID().GetCounter()))
        return false;
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    ResetValues();

    if (fullReset)
    {
        ai->TellError(requester, "Settings reset to defaults");
    }

    return true;
}