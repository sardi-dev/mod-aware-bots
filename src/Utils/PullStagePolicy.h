#ifndef AWARE_BOTS_PULL_STAGE_POLICY_H
#define AWARE_BOTS_PULL_STAGE_POLICY_H

#include <cmath>
#include <cstdint>

namespace PullStagePolicy
{
constexpr float SPREAD_YARDS = 3.0f;
constexpr float MELEE_BEHIND_YARDS = 3.0f;

struct State
{
    uint64_t target = 0;
    float x = 0, y = 0, z = 0;
    bool attempted = false;
    bool reserved = false;
    bool walking = false;
    bool holding = false;
};

constexpr float RangedDistance(float spellRange) { return spellRange * 0.7f; }
constexpr bool Spread(float distance) { return distance >= SPREAD_YARDS; }
constexpr bool ShouldStage(bool eligible, bool pulling, bool hasTarget, bool targetVisible)
{
    return eligible && pulling && (!hasTarget || !targetVisible);
}
constexpr bool SafeDistance(bool tankHasThreat, float distance, float tankDistance)
{
    return tankHasThreat || distance >= tankDistance;
}
inline float SegmentDistance(float ax, float ay, float az, float bx, float by, float bz,
                             float x, float y, float z)
{
    float const dx = bx - ax, dy = by - ay, dz = bz - az;
    float const length = dx * dx + dy * dy + dz * dz;
    float t = length > 0.0f ? ((x - ax) * dx + (y - ay) * dy + (z - az) * dz) / length : 0.0f;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    float const ox = ax + t * dx - x, oy = ay + t * dy - y, oz = az + t * dz - z;
    return std::sqrt(ox * ox + oy * oy + oz * oz);
}
constexpr bool BehindTank(float dx, float dy, float tankFromTargetX, float tankFromTargetY)
{
    return dx * tankFromTargetX + dy * tankFromTargetY > 0.0f;
}
}
#endif
