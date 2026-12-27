#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"

namespace ai
{
    class WaitForAttackTimeValue : public ManualSetValue<uint8>, public Qualified
	{
	public:
        WaitForAttackTimeValue(PlayerbotAI* ai) : ManualSetValue<uint8>(ai, 10), Qualified() {}
        virtual std::string Save() override { return std::to_string(value); }
        virtual bool Load(std::string inValue) override
        {
            int const seconds = std::stoi(inValue);
            if (seconds < 0 || seconds > 255)
                return false;
            value = static_cast<uint8>(seconds);
            return true;
        }
    };
}
