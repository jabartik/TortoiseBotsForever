#pragma once

#include "SpellInfo.h"

enum { CURRENT_GENERIC_SPELL, CURRENT_AUTOREPEAT_SPELL };
enum { SPELL_AURA_MOUNTED };
enum { TRIGGERED_NONE };
enum SpellCastResult { SPELL_CAST_OK, SPELL_FAILED_MOVING };

struct CastSpellExtraArgs
{
    explicit CastSpellExtraArgs(int) {}
};

struct Spell
{
    SpellInfo const* GetSpellInfo() const { return &info; }
    SpellInfo info;
};
