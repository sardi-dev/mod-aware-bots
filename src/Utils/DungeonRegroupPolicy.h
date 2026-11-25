#ifndef DUNGEON_REGROUP_POLICY_H
#define DUNGEON_REGROUP_POLICY_H

namespace DungeonRegroupPolicy
{
constexpr float distance = 20.0f;

constexpr bool Due(bool eligible, float leaderDistance, bool casting, bool sitting,
                   bool lowHealth, bool lowMana, bool leaderInSight)
{
    return eligible && leaderDistance > distance && !casting &&
           !(sitting && (lowHealth || lowMana) && leaderInSight);
}
}

#endif
