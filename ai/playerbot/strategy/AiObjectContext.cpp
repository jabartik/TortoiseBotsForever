
#include "playerbot/playerbot.h"
#include "Action.h"
#include "AiObjectContext.h"
#include "NamedObjectContext.h"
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
        // A stored row that could not be read goes back as it was, until the bot has a new value of that name.
        auto const kept = unreadValues.find(*i);
        if (kept != unreadValues.end())
        {
            if (data == kept->second.atSkip)
                data = kept->second.stored;
            else
                unreadValues.erase(kept);
        }
        if (data == "?")
            continue;

        std::string name = *i;
        std::ostringstream out;
        out << name;

        out << ">" << data;
        result.push_back(out.str());
    }
    // A row whose value could not even be made.
    for (auto const& [name, row] : unreadValues)
        if (!valueContexts.IsCreated(name))
            result.push_back(name + ">" + row.stored);
    return result;
}

void AiObjectContext::Load(std::list<std::string> data)
{
    for (std::list<std::string>::iterator i = data.begin(); i != data.end(); ++i)
    {
        std::string row = *i;
        std::vector<std::string> parts = split(row, '>');
        if (parts.empty() || parts.size() > 2) continue;

        std::string name = parts[0];
        std::string text = (parts.size() == 2) ? parts[1] : "";

        // A row that cannot be read is skipped and logged; the other rows are read as usual.
        UntypedValue* value = nullptr;
        TortoiseBots::orderguard::Run([&]
        {
            value = GetUntypedValue(name);
            if (value)
                value->Load(text);
            unreadValues.erase(name);
        }, [&](char const*)
        {
            unreadValues[name] = { text, value ? value->Save() : std::string() };
            sLog.outError("TortoiseBots: a stored value of character %llu cannot be read and is skipped: %s",
                static_cast<unsigned long long>(ai->GetBot()->GetGUID().GetCounter()), name.c_str());
        });
    }
}
