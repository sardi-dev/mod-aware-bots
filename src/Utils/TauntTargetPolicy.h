#ifndef PLAYERBOT_TAUNT_TARGET_POLICY_H
#define PLAYERBOT_TAUNT_TARGET_POLICY_H

namespace TauntTargetPolicy
{
// A target with no victim has not yet established an enemy to rescue from.
constexpr bool LostAggro(bool targetExists, bool targetIsPlayer, bool hasVictim, bool victimIsTank, bool hasAggro)
{
    return targetExists && !targetIsPlayer && hasVictim && !victimIsTank && !hasAggro;
}
}
#endif
