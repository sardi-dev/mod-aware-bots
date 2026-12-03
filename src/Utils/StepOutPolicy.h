#ifndef AWARE_BOTS_STEP_OUT_POLICY_H
#define AWARE_BOTS_STEP_OUT_POLICY_H

#include <cmath>
#include <ctime>

// BT-910: Shado-Pan Monastery proof run of build 79 (2026-12-03). A knockback put the tank on a sunken piece of navmesh,
// 14 polygons the rest of the floor does not join, about one yard below the floor and under two yards from it. The path
// to the leader was "no path", the teleport stayed held because the leader (a player) saw the tank, the walk to the leader
// ended at the edge of the pocket every time, and the ledge walk-off (LedgeWalkOffPolicy.h) looks for drops and spent its
// two tries on spots of the pocket itself. The run gave up on the regroup after 75 s with the tank 54 yd behind.
// A player in that spot hops up onto the floor beside him. The bot asks the navmesh the other way round: a path from the
// leader to the bot ends at the point of the leader's mesh nearest the bot. When that point is a short hop away (within
// MAX_FLAT_YARDS, at most MAX_RISE_YARDS up or MAX_DROP_YARDS down) the bot jumps there; the teleport rule is untouched.
// A hop needs a clear line (at eye height, or over a low wall at the height of the jump), unless it is a step across a
// seam or a curb: at most BLIND_HOP_YARDS flat and less than BLIND_HOP_MAX_DZ up or down, which the sight test can read
// as blocked when the bot stands below it (the pocket was 1 yd below the floor). A landing almost straight below or above
// the bot (another floor) always needs the clear line, so a hop never goes through a solid floor (review of fb49dc4).
namespace StepOutPolicy
{
// From this long without progress (the side step stage of the unstuck clock) the step out is tried.
constexpr time_t AFTER_SECONDS = 30;
constexpr time_t RETRY_SECONDS = 10;
constexpr unsigned MAX_TRIES = 3;
constexpr float MAX_FLAT_YARDS = 6.0f;
constexpr float MAX_RISE_YARDS = 1.5f;
constexpr float MAX_DROP_YARDS = 6.0f;
constexpr float BLIND_HOP_YARDS = 3.0f;
constexpr float BLIND_HOP_MAX_DZ = 1.5f;
// The sight line of a jump over a low wall or a railing, above both ends.
constexpr float JUMP_SIGHT_HEIGHT = 3.0f;

struct State
{
    unsigned tries = 0;
    time_t nextAt = 0;
};

constexpr bool Due(State const& state, time_t stuckFor, time_t now)
{
    return stuckFor >= AFTER_SECONDS && state.tries < MAX_TRIES && now >= state.nextAt;
}

// Call for every try, hop or not.
constexpr void NoteTry(State& state, time_t now)
{
    ++state.tries;
    state.nextAt = now + RETRY_SECONDS;
}

enum class Verdict
{
    HOP,
    TOO_FAR,
    TOO_HIGH,
    TOO_LOW,
    NO_SIGHT
};

// flat: yards from the bot to the landing on the ground plane; rise: the landing's height over the bot's (negative below);
// sight: a clear line at eye height or at JUMP_SIGHT_HEIGHT.
constexpr Verdict Judge(float flat, float rise, bool sight)
{
    if (flat > MAX_FLAT_YARDS)
        return Verdict::TOO_FAR;
    if (rise > MAX_RISE_YARDS)
        return Verdict::TOO_HIGH;
    if (-rise > MAX_DROP_YARDS)
        return Verdict::TOO_LOW;
    if (!sight && (flat > BLIND_HOP_YARDS || std::fabs(rise) >= BLIND_HOP_MAX_DZ))
        return Verdict::NO_SIGHT;
    return Verdict::HOP;
}

constexpr char const* VerdictText(Verdict verdict)
{
    switch (verdict)
    {
        case Verdict::HOP: return "hop";
        case Verdict::TOO_FAR: return "the nearest point of the leader's mesh is too far for a hop";
        case Verdict::TOO_HIGH: return "the nearest point of the leader's mesh is too high for a hop";
        case Verdict::TOO_LOW: return "the nearest point of the leader's mesh is too far down for a hop";
        case Verdict::NO_SIGHT: return "no clear line to the nearest point of the leader's mesh";
    }
    return "?";
}
}  // namespace StepOutPolicy

#endif
