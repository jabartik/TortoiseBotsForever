// Which enchantment slot a temporary weapon buff sits in. Since ForeverCore 0.1.45 an imbue (rogue poison, shaman weapon imbue) and a
// temporary enchant (sharpening stone, oil, lure) have a slot each and stay side by side (Spell::EffectEnchantItemTmp).
#pragma once

#include "Item.h"
#include "SpellInfo.h"

namespace tbhost
{
// The slot this spell's buff goes to, by the core's own rule.
inline EnchantmentSlot WeaponBuffSlot(SpellInfo const* spell)
{
    return spell && spell->HasEffect(SPELL_EFFECT_ENCHANT_ITEM_TEMPORARY_2) ? IMBUE_ENCHANTMENT_SLOT : TEMP_ENCHANTMENT_SLOT;
}

// For reports that show one buff per weapon: the imbue, else the stone or oil.
inline EnchantmentSlot ShownWeaponBuffSlot(Item const* weapon)
{
    return weapon->GetEnchantmentId(IMBUE_ENCHANTMENT_SLOT) ? IMBUE_ENCHANTMENT_SLOT : TEMP_ENCHANTMENT_SLOT;
}
}
