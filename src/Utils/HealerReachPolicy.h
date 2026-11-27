#ifndef AWARE_BOTS_HEALER_REACH_POLICY_H
#define AWARE_BOTS_HEALER_REACH_POLICY_H

// Zul'Farrak proof run 2026-11-27: a healer stood out of combat 35 yd from the tank for 45 s; the walk to the tank
// starts only beyond the heal distance (38.5 yd live), which is a fight distance, not where a healer waits between pulls.
namespace HealerReachPolicy
{
constexpr float QUIET_REACH_YARDS = 25.0f;

// Beyond this distance from the tank the healer walks to it: the heal distance in a fight, closer between pulls.
constexpr float Reach(bool inCombat, float healDistance)
{
    return inCombat || healDistance < QUIET_REACH_YARDS ? healDistance : QUIET_REACH_YARDS;
}
}

#endif
