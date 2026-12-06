#pragma once

#include "GearEarnPolicy.h"

// 5.4.8 removed the ranged slot: bows, guns, crossbows and wands are main hand items. Every upgrade found in the bags
// reaches EquipAction one by one, so a ranged item replaces the main hand only when it scores higher (or, when neither
// scores, deals more damage per second, the same rule as the "item upgrade" value), and the last upgrade checked
// cannot push out a better one equipped just before it.
namespace RangedEquipPolicy
{
inline bool ShouldReplaceMainHand(bool hasMainHand, float newScore, float mainHandScore, float newDps, float mainHandDps)
{
    return !hasMainHand || newScore > mainHandScore ||
           GearEarnPolicy::BetterZeroScore(newScore, mainHandScore, true, newDps, mainHandDps);
}
}
