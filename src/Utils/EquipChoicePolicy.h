/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_EQUIP_CHOICE_POLICY_H
#define AWARE_BOTS_EQUIP_CHOICE_POLICY_H

// BT-944: the bag scan accepted an item the usage check called equip, replace or bad equip, but the weapon branches then
// asked for a strictly higher score; for an empty hand a weapon without weighted stats scored 0 against 0 and stayed in
// the bags. An empty slot now takes any item the usage check accepted; a filled slot keeps the score comparison.
namespace EquipChoicePolicy
{
inline bool ShouldEquip(bool empty, bool equipUsage, float score, float oldScore, float replaceFactor)
{
    return (empty && equipUsage) || score > oldScore * replaceFactor;
}
}  // namespace EquipChoicePolicy

#endif
