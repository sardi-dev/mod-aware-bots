#pragma once

#include <cmath>
#include <cstdint>

// Pure decisions of the Temple of the Jade Serpent strategy, kept free of game types so tests/run.sh can check them.
namespace MopTjsPolicy
{
constexpr float PI = 3.14159265f;

// Wash Away (106334): the core takes a cone target as a quarter turn in front of the caster (90 degrees in total,
// Spell::SelectImplicitConeTargets), and Mari turns PI / 40 every 250 ms (spell_wash_away_tjs).
constexpr float WASH_AWAY_CORE_HALF_ARC = PI / 4.0f;
constexpr float WASH_AWAY_TURN_PER_SECOND = (PI / 40.0f) * 4.0f;
// A bot sees the beam move on the next look (about half a second) and then needs a moment to start running.
constexpr float WASH_AWAY_LEAD_SECONDS = 0.6f;

inline float WashAwayHalfAngle()
{
    return WASH_AWAY_CORE_HALF_ARC + WASH_AWAY_TURN_PER_SECOND * WASH_AWAY_LEAD_SECONDS;
}

// Hydrolance: Mari turns to one of three fixed directions, ripples along it, and 250 ms after the ripple aura ends
// the blast hits fixed points (boss_wise_mari.cpp StartHydrolance / FireHydrolance).
enum class HydrolanceSide : uint8_t
{
    Bottom,
    Right,
    Left
};

constexpr float HYDROLANCE_FACING_BOTTOM = 1.23f;
constexpr float HYDROLANCE_FACING_RIGHT = 3.55f;
constexpr float HYDROLANCE_FACING_LEFT = 5.25f;

inline float AngleGap(float a, float b)
{
    float gap = std::fabs(a - b);
    while (gap > 2.0f * PI)
        gap -= 2.0f * PI;
    return gap > PI ? 2.0f * PI - gap : gap;
}

inline HydrolanceSide SideFromFacing(float facing)
{
    float const bottom = AngleGap(facing, HYDROLANCE_FACING_BOTTOM);
    float const right = AngleGap(facing, HYDROLANCE_FACING_RIGHT);
    float const left = AngleGap(facing, HYDROLANCE_FACING_LEFT);
    if (right <= bottom && right <= left)
        return HydrolanceSide::Right;
    return left < bottom ? HydrolanceSide::Left : HydrolanceSide::Bottom;
}

// The blast points of the right and left sides (the five points the script casts 106105 at, 5 yd radius each).
constexpr int HYDROLANCE_BLAST_POINTS = 5;
constexpr float HYDROLANCE_BLAST_RADIUS = 5.0f;
constexpr float HYDROLANCE_BLAST_RIGHT[HYDROLANCE_BLAST_POINTS][2] = {
    {1035.333f, -2573.693f}, {1032.795f, -2570.971f}, {1030.878f, -2567.781f}, {1029.667f, -2564.263f},
    {1029.213f, -2560.569f}};
constexpr float HYDROLANCE_BLAST_LEFT[HYDROLANCE_BLAST_POINTS][2] = {
    {1061.411f, -2570.721f}, {1058.921f, -2573.487f}, {1055.910f, -2575.674f}, {1052.511f, -2577.188f},
    {1048.871f, -2577.961f}};

// The ripples start at the edge of Mari's body (the script adds her 16.5 yd reach to every step) and the pulses are
// 3.5 yd wide, 2 yd apart, seven of them; a margin covers the pulse that lands a tick late.
constexpr float HYDROLANCE_BODY_REACH = 16.5f;
constexpr float HYDROLANCE_PULSE_RADIUS = 3.5f;
constexpr float HYDROLANCE_LANE_END = 12.0f + 4.0f;

// The blast comes 250 ms after the ripple aura is removed; the zone stays live a little longer than that so the bot
// does not walk back in on the tick before it lands.
constexpr uint32_t HYDROLANCE_BLAST_HOLD_MS = 800;

inline bool BlastStillLive(uint32_t now, uint32_t lastActive, uint32_t holdMs = HYDROLANCE_BLAST_HOLD_MS)
{
    return static_cast<int32_t>(now - lastActive) < static_cast<int32_t>(holdMs);
}

// Jade Fire (107110): a stalker pool of 3.5 yd that ticks once a second for five seconds (Yu'lon's breath and the
// trail of the Jade Serpent waves).
constexpr float JADE_FIRE_RADIUS = 3.5f;

// Sha of Doubt: while Bounds of Reality holds, the Sha cannot be hurt and every figment fills with Gathering Doubt;
// at 30 stacks it bursts for the whole group and heals the Sha. Every fighter that is not a healer goes for a figment.
constexpr uint32_t GATHERING_DOUBT_BURST = 30;

inline bool FigmentFocus(bool boundsUp, bool healer, bool alreadyOnFigment)
{
    return boundsUp && !healer && !alreadyOnFigment;
}

// Higher is better: the figment closest to bursting first, the one that is on a healer before the others (the
// healer cannot kill it), the nearest one among equals.
inline float FigmentScore(uint32_t stacks, bool onHealer, float distance)
{
    float const progress = static_cast<float>(stacks > GATHERING_DOUBT_BURST ? GATHERING_DOUBT_BURST : stacks);
    return progress * 10.0f + (onHealer ? 150.0f : 0.0f) - distance * 0.1f;
}
}  // namespace MopTjsPolicy
