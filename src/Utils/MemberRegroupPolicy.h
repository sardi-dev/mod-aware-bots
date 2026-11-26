#ifndef AWARE_BOTS_MEMBER_REGROUP_POLICY_H
#define AWARE_BOTS_MEMBER_REGROUP_POLICY_H

#include <ctime>

namespace MemberRegroupPolicy
{
// How long the bot has had no target while a member's attacker stays out of its sight before it walks.
constexpr time_t NO_TARGET_SECONDS = 15;
constexpr time_t URGENT_NO_TARGET_SECONDS = 2;
// How long it walks at most in one such spell; then it waits until the attacker is in sight or gone.
constexpr time_t MAX_WALK_SECONDS = 30;
// It stays at least this much farther from the attacker than the tank is.
constexpr float BEHIND_TANK_YARDS = 2.0f;

// Since when the bot has no target while a member's attacker is out of its sight (0 = not now).
constexpr time_t NextSince(bool hiddenAttackerWithoutTarget, time_t since, time_t now)
{
    if (!hiddenAttackerWithoutTarget)
        return 0;
    return since ? since : now;
}

constexpr bool Urgent(bool nonTankVictim, unsigned attackers)
{
    return nonTankVictim || attackers >= 3;
}

constexpr bool ConsiderAttacker(bool hasValidTarget, bool visible)
{
    return !hasValidTarget && !visible;
}

constexpr bool SafeFromAttacker(bool hasTank, float distance, float tankDistance)
{
    return !hasTank || distance > tankDistance + BEHIND_TANK_YARDS;
}

constexpr bool ShouldWalk(time_t since, time_t now, bool urgent, bool hasTank, float botToAttacker,
                          float tankToAttacker)
{
    time_t const delay = urgent ? URGENT_NO_TARGET_SECONDS : NO_TARGET_SECONDS;
    return since != 0 && now - since >= delay && now - since < delay + MAX_WALK_SECONDS &&
        SafeFromAttacker(hasTank, botToAttacker, tankToAttacker);
}
}

#endif
