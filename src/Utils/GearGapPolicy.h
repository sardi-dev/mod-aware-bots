/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_GAP_POLICY_H
#define AWARE_BOTS_GEAR_GAP_POLICY_H

#include <cstdint>

// Gear audit of 2026-12-06: random bots of level 30 to 49 wore 11 of 17 slots at item level 23 to 28. The item usage
// value says "bad equip" for an item that lands in an empty slot but scores zero for the bot's spec (a plain armor piece
// with no stat weights), and every gear check of the module counted only "equip" and "replace" as an upgrade, so an empty
// slot stayed empty next to a vendor that sold something for it. A piece in an empty slot is worth having over a bare
// slot, so the shared rules below count it.
namespace GearGapPolicy
{
// An item is an upgrade for the bot when the usage value says equip or replace, or when it says bad equip and the slot it
// would go into is empty. Shirts and tabards are no gear (callers filter them with IsGearSlotType).
constexpr bool IsUpgrade(bool equipOrReplace, bool badEquip, bool slotEmpty)
{
    return equipOrReplace || (badEquip && slotEmpty);
}

// Core inventory types of the slots the audit counts: every equipment slot except the shirt and the tabard.
constexpr uint32_t INVTYPE_BODY_SHIRT = 4;
constexpr uint32_t INVTYPE_TABARD_SLOT = 19;

constexpr bool IsGearSlotType(uint32_t inventoryType)
{
    return inventoryType != 0 && inventoryType != INVTYPE_BODY_SHIRT && inventoryType != INVTYPE_TABARD_SLOT;
}
}  // namespace GearGapPolicy

#endif
