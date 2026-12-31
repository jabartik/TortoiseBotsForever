#pragma once
#include "Trigger.h"
#include "triggers/ChatCommandTrigger.h"
#include "triggers/WorldPacketTrigger.h"
#include "playerbot/ChatHelper.h"

namespace ai
{
    class ExternalEventHelper
    {
    public:
        ExternalEventHelper(AiObjectContext* aiObjectContext) : aiObjectContext(aiObjectContext) {}

        bool ParseChatCommand(std::string const& command, Player* owner, bool forceCommand, bool& chatCommand,
                              std::string const& exact, bool protectHealerReturn)
        {
            if (HandleCommand(exact, "", owner, forceCommand, &chatCommand))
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

                // These actions record a movement order, which clears the healer's return attempt.
                if (protectHealerReturn && (name == "follow" || name == "stay" || name == "guard" || name == "free" ||
                    name == "wander" || name == "flee" || name == "runaway" || name == "warning" || name == "grind" ||
                    name == "attack" || name == "tank attack" || name == "nc"))
                    return true;
                if (HandleCommand(name, param, owner, forceCommand, &chatCommand))
                    return true;
            }

            if (!ChatHelper::parseable(command))
                return false;

            if (command.find("Hvalue:help") != std::string::npos || command.find("[h:") != std::string::npos)
            {
                HandleCommand("help", command, owner, false, &chatCommand);
                return true;
            }

            if (owner && owner->GetSession() && HasNetworkTransportCompat(owner->GetSession()))
            {
                HandleCommand("c", command, owner);
                HandleCommand("t", command, owner);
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
                           bool* chatCommand = nullptr)
        {
            Trigger* trigger = aiObjectContext->GetTrigger(name);
            if (!trigger)
                return false;

            if (chatCommand)
                *chatCommand = param.empty() && dynamic_cast<ChatCommandTrigger*>(trigger) != nullptr;
            if(!forceCommand)
                trigger->ExternalEvent(param, owner);
            else
                trigger->ExternalEventForce(param, owner);
            trigger->SetExternalEvent(true);
            return true;
        }

    private:
        AiObjectContext* aiObjectContext;
    };
}
