#pragma once
#include "Trigger.h"
#include "triggers/WorldPacketTrigger.h"
#include "playerbot/ChatHelper.h"

namespace ai
{
    class ExternalEventHelper
    {
    public:
        ExternalEventHelper(AiObjectContext* aiObjectContext) : aiObjectContext(aiObjectContext) {}

        bool ParseChatCommand(std::string command, Player* owner = NULL, bool fromAddon = false)
        {
            std::string linkCommand = ChatHelper::parseValue("command", command);
            bool forceCommand = false;

            if (!linkCommand.empty())
            {
                command = linkCommand;
                forceCommand = true;
            }

            if (HandleCommand(command, "", owner, forceCommand, fromAddon))
                return true;

            size_t i = std::string::npos;
            while (true)
            {
                size_t found = command.rfind(" ", i);
                if (found == std::string::npos || !found)
                    break;

                std::string name = command.substr(0, found);
                std::string param = command.substr(found + 1);

                i = found - 1;

                if (HandleCommand(name, param, owner, forceCommand, fromAddon))
                    return true;
            }

            if (!ChatHelper::parseable(command))
                return false;

            if (command.find("Hvalue:help") != std::string::npos || command.find("[h:") != std::string::npos)
            {
                HandleCommand("help", command, owner, false, fromAddon);
                return true;
            }

            if (owner->GetSession() && HasNetworkTransportCompat(owner->GetSession()))
            {
                HandleCommand("c", command, owner, false, fromAddon);
                HandleCommand("t", command, owner, false, fromAddon);
            }
            return true;
        }

        bool HandlePacket(std::map<uint16, std::string> &handlers, const WorldPacket &packet, Player* owner = NULL)
        {
            uint16 opcode = packet.GetOpcode();
            std::string name = handlers[opcode];
            if (name.empty())
                return true;

            Trigger* trigger = aiObjectContext->GetTrigger(name);
            if (!trigger)
                return true;

            Event event = trigger->Check();
            if (!event.getSource().empty())
                return false;

            WorldPacket p(packet);
            trigger->SetExternalEvent(true);
            trigger->ExternalEvent(p, owner);

            return true;
        }

        bool HandleCommand(std::string name, std::string param, Player* owner = NULL, bool forceCommand = false,
            bool fromAddon = false)
        {
            Trigger* trigger = aiObjectContext->GetTrigger(name);
            if (!trigger)
                return false;

            if(!forceCommand)
                trigger->ExternalEvent(param, owner, fromAddon);
            else
                trigger->ExternalEventForce(param, owner, fromAddon);
            trigger->SetExternalEvent(true);
            return true;
        }

    private:
        AiObjectContext* aiObjectContext;
    };
}
