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

// Shado-Pan Monastery proof run of build 79 (2026-12-03, BT-909): the tank stood on a piece of navmesh the rest of the
// floor does not join, 54 yd behind the leader, and the healer walked 31 yd toward the leader and back to the nearest
// point by the tank every 7 s for 95 s, until the run gave up on the regroup. Between pulls a tank the healer has no whole
// path to is not a heal position: the follow and unstuck code bring the tank back, and the healer goes with the leader.
// In a fight the walk stays (as near as the mesh goes is better than nothing for a heal).
constexpr bool WalksToTank(bool inCombat, bool wholePath)
{
    return inCombat || wholePath;
}

// One "[HEAL] ... leaves ... to the follow" line at most this often per healer.
constexpr unsigned UNREACHABLE_LOG_GAP_SECONDS = 30;
}

#endif
