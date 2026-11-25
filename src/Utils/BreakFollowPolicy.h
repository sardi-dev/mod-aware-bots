#ifndef AWARE_BOTS_BREAK_FOLLOW_POLICY_H
#define AWARE_BOTS_BREAK_FOLLOW_POLICY_H

namespace BreakFollowPolicy
{
// A group break ends before the follower is left outside normal regroup range.
constexpr float MAX_LEADER_DISTANCE = 20.0f;

constexpr bool EndSoloBreak(bool grouped, bool inFinder)
{
    return grouped || inFinder;
}

// Following is not a reason to end it: every grouped bot follows its leader, and a group break is a pause near the leader.
constexpr bool EndGroupBreak(bool grouped, bool leaderAvailable, bool sameMap, float distance)
{
    return !grouped || !leaderAvailable || !sameMap || distance > MAX_LEADER_DISTANCE;
}
}

#endif
