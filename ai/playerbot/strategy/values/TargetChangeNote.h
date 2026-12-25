#pragma once

#include "ObjectGuid.h"
#include "playerbot/policy/combat/TargetChangePolicy.h"

#include <string>

class PlayerbotAI;
class Unit;

namespace ai
{
    // What the last target pick of one value returned, for the run's
    // `target-change` event (one event per change, bounded by the run side).
    struct TargetPickNote
    {
        ObjectGuid guid;
        std::string label;
    };

    // Notes the pick when it differs from `last` and the bot is in a live run.
    void NoteTargetPick(PlayerbotAI* ai, TargetPickNote& last, Unit* target, targetchange::TargetPick pick);
}
