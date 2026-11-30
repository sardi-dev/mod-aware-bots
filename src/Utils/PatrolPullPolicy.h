/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Role sheet tank.md: a human tank waits for a patrol to walk away before pulling the pack next to it. The Slave Pens
 * proof run (2026-11-30, map 547) pulled a Coilfang Collaborator while the boss Mennu, on a two-point waypoint path 33 yd
 * from the pull, walked down the ramp and joined with two Technicians and a Tempest: 15 creatures, a wipe. The decision
 * is pure (free of game types, tests/ builds it): the caller reads the distances and the movement type.
 */

#ifndef _PLAYERBOT_PATROLPULLPOLICY_H
#define _PLAYERBOT_PATROLPULLPOLICY_H

namespace PatrolPullPolicy
{
// A creature that walks into the pull must not join it: the zone to keep clear is its aggro radius plus this margin
// (the tank's stand is not the mark, and a pack member that drifts a few yards still counts as the pack).
constexpr float MARGIN_YARDS = 10.0f;
// A boss on patrol always counts and gets a wider margin: one that joins costs the whole group, not one add.
constexpr float BOSS_MARGIN_YARDS = 20.0f;
// How far ahead a patrol is projected at its closing speed ("will soon be within").
constexpr float LOOKAHEAD_SECONDS = 6.0f;
constexpr float BOSS_LOOKAHEAD_SECONDS = 10.0f;
// The first reading of a creature has no earlier one to measure a speed from; a walking creature is assumed to close at
// this rate for one more reading (the scan runs once a second, so the guess lasts about a second).
constexpr float ASSUMED_CLOSING_YARDS_PER_SECOND = 2.5f;
// Slower than this the distance did not change: not closing.
constexpr float MIN_CLOSING_YARDS_PER_SECOND = 0.3f;
// The hold ends after this long and the tank pulls anyway, so a patrol that never leaves cannot hold a route's own step
// timeout (180 s) or the owner's patience.
constexpr unsigned HOLD_CAP_SECONDS = 25;
// A creature this near the mark is part of its pack (it is pulled by the social link anyway); a wanderer of the pack
// drifting about must not hold every pull. A boss is never part of a pack.
constexpr float PACK_YARDS = 10.0f;
// `previousDistance` of a creature seen for the first time.
constexpr float NO_READING = -1.0f;

struct Patrol
{
    // Distance now, from the nearer of the pull spot (the mark) and the tank's stand.
    float distance;
    // The same distance `seconds` ago, or NO_READING.
    float previousDistance;
    float seconds;
    float aggroRadius;
    bool boss;
    // Walks a waypoint path, or moves at all. A creature that stands without a path does not count: an idle member of
    // a pack that would have noticed the group already.
    bool onPath;
};

// Yards per second the creature comes nearer (negative when it walks away); 0 without a usable earlier reading.
constexpr float ClosingSpeed(float distance, float previousDistance, float seconds)
{
    return previousDistance < 0.0f || seconds <= 0.0f ? 0.0f : (previousDistance - distance) / seconds;
}

constexpr bool PackMember(float distanceToMark, bool boss)
{
    return !boss && distanceToMark <= PACK_YARDS;
}

// The creature is inside the zone to keep clear, or reaches it within the lookahead at its closing speed.
constexpr bool Threatens(Patrol const& patrol)
{
    if (!patrol.onPath)
        return false;
    float const reach = patrol.aggroRadius + (patrol.boss ? BOSS_MARGIN_YARDS : MARGIN_YARDS);
    if (patrol.distance <= reach)
        return true;
    float const closing = patrol.previousDistance < 0.0f
        ? ASSUMED_CLOSING_YARDS_PER_SECOND
        : ClosingSpeed(patrol.distance, patrol.previousDistance, patrol.seconds);
    if (closing < MIN_CLOSING_YARDS_PER_SECOND)
        return false;
    float const lookahead = patrol.boss ? BOSS_LOOKAHEAD_SECONDS : LOOKAHEAD_SECONDS;
    return patrol.distance - closing * lookahead <= reach;
}

constexpr bool CapReached(unsigned heldSeconds)
{
    return heldSeconds >= HOLD_CAP_SECONDS;
}

// True: the tank holds the pull. `anyThreat` is Threatens() of at least one creature; `heldSeconds` is how long the hold
// has lasted.
constexpr bool Hold(bool anyThreat, unsigned heldSeconds)
{
    return anyThreat && !CapReached(heldSeconds);
}

constexpr bool Hold(Patrol const& patrol, unsigned heldSeconds)
{
    return Hold(Threatens(patrol), heldSeconds);
}
}  // namespace PatrolPullPolicy

#endif
