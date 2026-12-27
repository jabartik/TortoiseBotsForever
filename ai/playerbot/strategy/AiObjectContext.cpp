
#include "playerbot/playerbot.h"
#include "Action.h"
#include "AiObjectContext.h"
#include "NamedObjectContext.h"
#include "Trigger.h"
#include "runtime/policy/OrderGuardPolicy.h"


using namespace ai;

void AiObjectContext::ClearValues(std::string findName)
{
    std::set<std::string> names = valueContexts.GetCreated();
    for (std::set<std::string>::iterator i = names.begin(); i != names.end(); ++i)
    {
        UntypedValue* value = GetUntypedValue(*i);
        if (!value)
            continue;

        if (!findName.empty() && i->find(findName) != 0)
            continue;

        valueContexts.Erase(*i);
    }
}

void AiObjectContext::ClearExpiredValues(std::string findName, uint32 interval)
{
    std::vector<std::string> namesToErase;
    std::set<std::string> names = valueContexts.GetCreated();

    for (const auto& name : names)
    {
        UntypedValue* value = GetUntypedValue(name);
        if (!value || value->Protected())
            continue;

        if (!findName.empty() && name.find(findName) == std::string::npos)
            continue;

        if ((!interval && !value->Expired()) || (interval && !value->Expired(interval)))
            continue;

        namesToErase.push_back(name);
    }

    for (const auto& name : namesToErase)
    {
        valueContexts.Erase(name);
    }
}


std::string AiObjectContext::FormatValues(std::string findName)
{
    std::ostringstream out;
    std::set<std::string> names = valueContexts.GetCreated();
    for (std::set<std::string>::iterator i = names.begin(); i != names.end(); ++i)
    {
        UntypedValue* value = GetUntypedValue(*i);
        if (!value)
            continue;

        if (!findName.empty() && i->find(findName) == std::string::npos)
            continue;

        std::string text = value->Format();
        if (text == "?")
            continue;

        out << "{" << *i << "=" << text << "}|";
    }
    out.seekp(-1, out.cur);
    return out.str();
}

void AiObjectContext::Update()
{
    /* Disabled until there is actually a strategy, trigger, action or value that has the Update() method. Currently this takes 8% cpu and does 'NOTHING'.
    strategyContexts.Update();
    triggerContexts.Update();
    actionContexts.Update();
    valueContexts.Update();
    */
}

void AiObjectContext::Reset()
{
    strategyContexts.Reset();
    triggerContexts.Reset();
    actionContexts.Reset();
    valueContexts.Reset();
}

std::list<std::string> AiObjectContext::Save()
{
    std::list<std::string> result;

    std::set<std::string> names = valueContexts.GetCreated();
    for (std::set<std::string>::iterator i = names.begin(); i != names.end(); ++i)
    {
        UntypedValue* value = GetUntypedValue(*i);
        if (!value)
            continue;

        std::string data = value->Save();
        if (data == "?")
            continue;

        std::string name = *i;
        std::ostringstream out;
        out << name;

        out << ">" << data;
        result.push_back(out.str());
    }
    return result;
}

void AiObjectContext::ResetExternalTriggers()
{
    triggerContexts.ResetIf([](Trigger const& trigger) { return trigger.CanHoldExternalEvent(); });
}

bool AiObjectContext::Load(std::list<std::string> data)
{
    bool positionsRead = true;
    for (std::list<std::string>::iterator i = data.begin(); i != data.end(); ++i)
    {
        std::string row = *i;
        std::vector<std::string> parts = split(row, '>');
        // A place's name may hold a '>': the positions row is split at its first one only.
        std::string const positionKey = "position>";
        if (parts.size() > 2 && row.compare(0, positionKey.size(), positionKey) == 0)
            parts = { "position", row.substr(positionKey.size()) };
        if (parts.empty() || parts.size() > 2) continue;

        std::string name = parts[0];
        std::string text = (parts.size() == 2) ? parts[1] : "";

        // A row that cannot be read is skipped and logged; the other rows are read as usual.
        TortoiseBots::orderguard::Run([&]
        {
            if (UntypedValue* value = GetUntypedValue(name))
            {
                if (!value->Load(text) && name == "position")
                    positionsRead = false;
            }
        }, [&](char const*)
        {
            if (name == "position")
                positionsRead = false;
            sLog.outError("TortoiseBots: a stored value of character %llu cannot be read and is skipped: %s",
                static_cast<unsigned long long>(ai->GetBot()->GetGUID().GetCounter()), name.c_str());
        });
    }
    return positionsRead;
}
