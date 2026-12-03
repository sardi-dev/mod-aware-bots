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
// In a fight the walk stays (as near as the mesh goes is better than nothing for a heal). Review of fb49dc4: a partial path
// whose end is far from the tank was cut short by the polygon limit of the path search (74), not by a gap in the mesh, so
// that tank is walked to as before; only a partial path that ends within POCKET_EDGE_YARDS of him (the edge nearest a tank
// on a pocket: 2.9 yd in Shado-Pan) or no path at all leaves him to the follow. Dungeons and raids only (the caller).
constexpr float POCKET_EDGE_YARDS = 8.0f;

enum class TankPath
{
    WHOLE,       // a whole path, or one too long for the point limit (still a way)
    PARTIAL,     // the path ends short of the tank
    NONE         // no path at all
};

constexpr bool WalksToTank(bool inCombat, TankPath path, float endToTankYards)
{
    return inCombat || path == TankPath::WHOLE || (path == TankPath::PARTIAL && endToTankYards > POCKET_EDGE_YARDS);
}

// One "[HEAL] ... leaves ... to the follow" line at most this often per healer.
constexpr unsigned UNREACHABLE_LOG_GAP_SECONDS = 30;
}

#endif
