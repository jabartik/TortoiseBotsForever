
#include "playerbot/playerbot.h"
#include "playerbot/ChatLinkScan.h"
#include "SetValueAction.h"

using namespace ai;

bool SetValueAction::Execute(Event& event)
{
    Player* requester = event.GetOwner() ? event.GetOwner() : GetMaster();
    if (!requester)
        return false;

    std::string param = event.GetParam();
    std::string value;

    if (param.find("group size ") == 0)
    {
        value = param.substr(std::string("group size ").size());

        int32 parsed = 0;
        if (!Qualified::isValidNumberString(value) || !ai::chatlink::ParseSigned(value, parsed))
        {
            ai->TellPlayer(requester, "Incorrect value " + value + " allowed values: -1,0,1,2,3,4,5,20,40", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            return false;
        }

        int32 const type = parsed;

        switch (type)
        {
        case -1:
        case 0:
        case 1:
        case 2:
        case 3:
        case 4:
        case 5:
        case 20:
        case 40:
            SET_AI_VALUE2(int32, "manual saved int", "grouper override", type);

            if (type == -1)
            {
                ai->TellPlayer(requester, "Prefered group size reset to random:", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
                value = std::to_string((uint8)ai->GetGrouperType());
            }

            if (type == 0)
            ai->TellPlayer(requester, "Prefered group size set to solo.", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            else if (type == 1)
                ai->TellPlayer(requester, "Prefered group size set to allow others to invite.", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            else
                ai->TellPlayer(requester, "Prefered group size set to invite up to " + value, PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);

            return true;
            break;
        default:
            ai->TellPlayer(requester, "Incorrect value " + value + " allowed values: -1,0,1,2,3,4,5,20,40", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        }
        return false;
    }
    else if (param.find("guild size ") == 0)
    {
        value = param.substr(std::string("guild size ").size());

        int32 parsed = 0;
        if (!Qualified::isValidNumberString(value) || !ai::chatlink::ParseSigned(value, parsed) || parsed < -1 || parsed > 250)
        {
            ai->TellPlayer(requester, "Incorrect value " + value + " needs to be a number from -1 to 250.", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            return false;
        }

        std::vector<int32> ranges = { 0,30,50,70,120,250 };

        int32 type = parsed;

        // -1 is "random": it is not rounded up to a size.
        for (auto& r : ranges)
        {
            if (type == -1 || type > r)
                continue;

            type = r;
            break;
        }
        SET_AI_VALUE2(int32, "manual saved int", "guilder override", type);

        if (type == -1)
        {
            ai->TellPlayer(requester, "Prefered guild size reset to random:", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            value = std::to_string((uint8)ai->GetGuilderType());
        }

        ai->TellPlayer(requester, "Prefered guild size set to " + (type == -1 ? value : std::to_string(type)), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        return true;
    }
    else if (param.find("rpg style ") == 0)
    {
        value = param.substr(std::string("rpg style ").size());

        int32 parsed = 0;
        if (!Qualified::isValidNumberString(value) || !ai::chatlink::ParseSigned(value, parsed) || parsed < -1 || parsed > 100)
        {
            ai->TellPlayer(requester, "Incorrect value " + value + " needs to be a number from -1 to 100.", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            return false;
        }

        int32 const style = parsed;

        SET_AI_VALUE2(int32, "manual saved int", "rpg style override", style);

        if (style == -1)
        {
            ai->TellPlayer(requester, "Prefered rpg style reset to random:", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
            value = std::to_string((uint8)ai->GetFixedBotNumber(BotTypeNumber::RPG_STYLE_NUMBER, 100));
        }

        ai->TellPlayer(requester, "Prefered rpg style set to " + (style == -1 ? value : std::to_string(style)), PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
        return true;
    }

    ai->TellPlayer(requester, "Correct usage: set value <value name> <value>", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);
    ai->TellPlayer(requester, "Values supported: group size, guild size", PlayerbotSecurityLevel::PLAYERBOT_SECURITY_ALLOW_ALL, false);

    return true;
}