#pragma once

#include "ObjectGuid.h"
#include "SpellInfo.h"

enum { CURRENT_GENERIC_SPELL, CURRENT_AUTOREPEAT_SPELL };
enum { SPELL_AURA_MOUNTED };
enum { TRIGGERED_NONE };
enum SpellCastResult { SPELL_CAST_OK, SPELL_FAILED_MOVING, SPELL_FAILED_LINE_OF_SIGHT };

struct CastSpellExtraArgs
{
    explicit CastSpellExtraArgs(int) {}
};

struct Spell
{
    struct Targets
    {
        ObjectGuid GetGOTargetGUID() const { return gameObject; }
        ObjectGuid gameObject;
    } m_targets;

    SpellInfo const* GetSpellInfo() const { return &info; }
    SpellInfo info;
};
