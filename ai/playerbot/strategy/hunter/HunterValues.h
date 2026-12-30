#pragma once

#include "playerbot/HunterSwitchPolicy.h"
#include "playerbot/HunterFlarePolicy.h"
#include "playerbot/PlayerbotAI.h"
#include "playerbot/strategy/Value.h"
#include "playerbot/strategy/AiObjectContext.h"

namespace ai
{
    // "manual int" slot shared by the revive action and trigger: the second of
    // the last started Revive Pet cast, 0 once the pet has been seen alive
    // again. Kept on the AI, not the action, so the per-tick trigger can drop
    // the hold when a revive succeeds (runtime/PetRevivePolicy.h).
    inline constexpr char kPetReviveAttemptValue[] = "pet revive attempt sec";

    // Per-bot kit-switch dwell and dead-zone step-out bookkeeping
    // (HunterSwitchPolicy.h). Hunter-only: registered in HunterAiObjectContext,
    // so other classes get a null value and callers must check for it.
    class HunterKitStateValue : public ManualSetValue<HunterKitState&>
    {
    public:
        HunterKitStateValue(PlayerbotAI* ai) : ManualSetValue<HunterKitState&>(ai, data, "hunter kit state") {}
    private:
        HunterKitState data = HunterKitState();
    };

    inline HunterKitState* GetHunterKitState(PlayerbotAI* ai)
    {
        AiObjectContext* context = ai ? ai->GetAiObjectContext() : nullptr;
        Value<HunterKitState&>* value = context ? context->GetValue<HunterKitState&>("hunter kit state") : nullptr;
        return value ? &value->Get() : nullptr;
    }

    // Last seen spots of the attackers the bot tracks, for Flare (HunterFlarePolicy.h). `guids` mirrors the policy's slots,
    // because the policy keys a unit by GuidKeyCompat, which cannot be turned back into a guid. Hunter-only, as the kit state.
    struct HunterFlareState
    {
        FlareSightMemory memory;
        ObjectGuid guids[kFlareSightSlots];
    };

    class HunterFlareStateValue : public ManualSetValue<HunterFlareState&>
    {
    public:
        HunterFlareStateValue(PlayerbotAI* ai) : ManualSetValue<HunterFlareState&>(ai, data, "hunter flare state") {}
    private:
        HunterFlareState data = HunterFlareState();
    };

    inline HunterFlareState* GetHunterFlareState(PlayerbotAI* ai)
    {
        AiObjectContext* context = ai ? ai->GetAiObjectContext() : nullptr;
        Value<HunterFlareState&>* value = context ? context->GetValue<HunterFlareState&>("hunter flare state") : nullptr;
        return value ? &value->Get() : nullptr;
    }
}
