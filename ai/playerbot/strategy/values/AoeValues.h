#pragma once
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/AiObjectContext.h"
#include "playerbot/strategy/Value.h"

namespace ai
{
    class AoePositionValue : public CalculatedValue<WorldPosition>
	{
	public:
        AoePositionValue(PlayerbotAI* ai) : CalculatedValue<WorldPosition>(ai, "aoe position") {}

	public:
        virtual WorldPosition Calculate();
    };

    class AoeCountValue : public CalculatedValue<uint8>
	{
	public:
        AoeCountValue(PlayerbotAI* ai) : CalculatedValue<uint8>(ai, "aoe count") {}

	public:
        // `spell` (may be null): the area spell the count is for. A unit immune to the spell or to its school does not count
        // (AreaSpellSafetyPolicy.h CountsForAreaTargets), so an "N or more targets" row never fires for a pack the spell
        // cannot touch.
        static std::list<ObjectGuid> FindMaxDensity(Player* bot, float range = 100.0f, SpellInfo const* spell = nullptr);
        // The size of that cluster for a running channel's own spell.
        static uint8 CountFor(Player* bot, SpellInfo const* spell);
        // True when `unit` is immune to `spell` or to its school (the cast-time checks: the spell's effects, the damage
        // school, the creature template's school mask).
        static bool ImmuneToAreaSpell(Player* bot, Unit* unit, SpellInfo const* spell);
        virtual uint8 Calculate() override;
    };

    class HasAreaDebuffValue : public BoolCalculatedValue, public Qualified
    {
    public:
        HasAreaDebuffValue(PlayerbotAI* ai) : BoolCalculatedValue(ai), Qualified() {}

        Unit* GetTarget()
        {
            AiObjectContext* ctx = AiObject::context;

            return ctx->GetValue<Unit*>(qualifier)->Get();
        }
        virtual bool Calculate() override;
    };
}
