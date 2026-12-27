#pragma once
#include <string>

// A player's order for a Seal: remembered per bot, so no rule of the bot replaces that Seal while it lasts
// (SealOrderHolds, runtime/policy/class/JudgementUpkeepPolicy.h). Include after playerbot.h.
namespace ai
{
	// The Seal a player ordered last; empty once the bot casts a Seal of its own again.
	inline constexpr char const* kPlayerSealKey = "player seal order";

	// A player ordered `spell`: remember it, when it is a Seal.
	inline void NotePlayerSealOrder(PlayerbotAI* ai, std::string const& spell)
	{
		if (spell.rfind("seal of ", 0) == 0)
			ai->GetAiObjectContext()->GetValue<std::string>("manual string", kPlayerSealKey)->Set(spell);
	}

	// The ordered Seal is still on the bot.
	inline bool PlayerSealHeld(PlayerbotAI* ai, Player* bot)
	{
		std::string const seal = ai->GetAiObjectContext()->GetValue<std::string>("manual string", kPlayerSealKey)->Get();
		return !seal.empty() && ai->HasAura(seal, bot);
	}
}
