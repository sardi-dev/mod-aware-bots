#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "MopTjsState.h"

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

// The bottom side blasts the ten Hydrolance stalkers along the north rim of the lower pool (creature 56542, z 170.29), 8 yd
// each (spell 106267 on Wowhead, Mists of Pandaria Classic). The proof run of 2026-12-02 (build 76) stood the group and the
// leader there (1057.9, -2542.2): every one of them took 51k to 134k at 10:57:15 and the leader died to it later. The pool
// rule alone did not cover a bot standing a little above the pool floor (z 170.9), which the blast still reaches.
constexpr int HYDROLANCE_BOTTOM_POINTS = 10;
constexpr float HYDROLANCE_BOTTOM_RADIUS = 8.0f;
constexpr float HYDROLANCE_BLAST_BOTTOM[HYDROLANCE_BOTTOM_POINTS][2] = {
    {1070.37f, -2553.73f}, {1068.62f, -2549.29f}, {1065.88f, -2545.26f}, {1062.45f, -2541.35f}, {1058.21f, -2538.86f},
    {1054.23f, -2537.28f}, {1051.66f, -2545.79f}, {1050.25f, -2536.33f}, {1045.61f, -2535.87f}, {1040.67f, -2536.93f}};

// The blast points of one side, or nullptr (and a count of 0) when the side has none.
inline float const (*BlastPoints(HydrolanceSide side, int& count))[2]
{
    switch (side)
    {
        case HydrolanceSide::Bottom:
            count = HYDROLANCE_BOTTOM_POINTS;
            return HYDROLANCE_BLAST_BOTTOM;
        case HydrolanceSide::Right:
            count = HYDROLANCE_BLAST_POINTS;
            return HYDROLANCE_BLAST_RIGHT;
        case HydrolanceSide::Left:
            count = HYDROLANCE_BLAST_POINTS;
            return HYDROLANCE_BLAST_LEFT;
    }
    count = 0;
    return nullptr;
}

inline float BlastRadius(HydrolanceSide side)
{
    return side == HydrolanceSide::Bottom ? HYDROLANCE_BOTTOM_RADIUS : HYDROLANCE_BLAST_RADIUS;
}

// True when (x, y) is within `margin` yards of a blast point of that side.
inline bool InBlast(HydrolanceSide side, float x, float y, float margin = 0.0f)
{
    int count = 0;
    float const (*points)[2] = BlastPoints(side, count);
    float const radius = BlastRadius(side) + margin;
    for (int i = 0; i < count; ++i)
    {
        float const dx = x - points[i][0];
        float const dy = y - points[i][1];
        if (dx * dx + dy * dy <= radius * radius)
            return true;
    }
    return false;
}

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

// BT-860: the step out of a hazard is a short straight line that the avoid action has already checked for collision
// (CanTakeStepTowards). When MoveTo refuses it because its own height search or path test found nothing (the refusals of
// BT-846 on stairs and ledges), the bot standing in Sha Residue took 8 to 9 thousand a second for a minute instead of
// moving; those two refusals, and only those, are answered with the checked step itself.
inline bool RefusalAllowsDirectStep(std::string_view why)
{
    return why.starts_with("no ground height or no path found near the spot") || why.starts_with("path not walkable");
}

// BT-861: the movement multiplier silences every other walk while the bot can escape a hazard, on the promise that the
// avoid action walks. When that step was refused (BT-846 family) the bot stood in the hazard and no other action could
// move it either: the Jade Serpent group stood in Sha Residue and never walked to the next Corrupt Living Water. A failed
// avoid step lifts the silence for this long.
constexpr uint32_t AVOID_FAILED_HOLD_MS = 3000;

inline bool AvoidSilencesMovement(bool canEscape, bool avoidFailed, uint32_t now, uint32_t failedAtMs)
{
    return canEscape && !(avoidFailed && static_cast<int32_t>(now - failedAtMs) < static_cast<int32_t>(AVOID_FAILED_HOLD_MS));
}

// BT-874: which add of Wise Mari's first phase a damage dealer or the tank takes. Build 77 (Jade Serpent, 12:52 to 12:59):
// the second Corrupt Living Water parked far away on its partial path with the healer as its victim, the group stood
// at the first fountain for five minutes and the Bubble Burst never came. An add that stands on top of a group member
// comes first (the three droplets the first water leaves hit the healer for 55 seconds while the group looked at the
// next water), then the waters, then the droplets, the nearer one within each; an add the bot could not walk to lately
// comes after the others, so one that cannot be reached does not hold the whole group.
struct AddCandidate
{
    bool isWater = false;
    bool onGroupMember = false;  // its victim is a player of the group and it stands within ENGAGED_ADD_YARDS of this bot
    bool recentlyUnreachable = false;
    float distance = 0.0f;
};

constexpr float ENGAGED_ADD_YARDS = 25.0f;
constexpr uint32_t UNREACHABLE_HOLD_MS = MopTjsState::ADD_HOLD_MS;

constexpr int AddRank(AddCandidate const& add)
{
    int const base = add.onGroupMember ? 0 : (add.isWater ? 1 : 2);
    return add.recentlyUnreachable ? base + 3 : base;
}

// Index of the candidate to take, or -1 when there is none.
inline int PickAdd(AddCandidate const* adds, size_t count)
{
    int best = -1;
    for (size_t i = 0; i < count; ++i)
    {
        if (best < 0)
        {
            best = int(i);
            continue;
        }
        int const rank = AddRank(adds[i]);
        int const bestRank = AddRank(adds[best]);
        if (rank < bestRank || (rank == bestRank && adds[i].distance < adds[best].distance))
            best = int(i);
    }
    return best;
}

// An add is skipped for UNREACHABLE_HOLD_MS after the walk to it was refused; the clock may wrap.
inline bool StillUnreachable(uint32_t now, uint32_t markedAtMs)
{
    return markedAtMs != 0 && static_cast<int32_t>(now - markedAtMs) < static_cast<int32_t>(UNREACHABLE_HOLD_MS);
}

// BT-899: reaching the add of the first phase. Build 79, proof runs of 2026-12-03 (11:06 and the debug run 12:05): the
// fourth Corrupt Living Water spawns on the east fountain (1075.2, -2561.3), a platform the navmesh does not join to the
// walkway, and chases the healer. A creature that cannot path to its victim evades after five seconds (the fork's
// CREATURE_NOPATH_EVADE_TIME), so it stood at its spawn at full health while the tank, 20 yd away on the south platform,
// had it as target with no sight and the casters failed every cast with "line of sight". The walk by path ended on a partial
// path and hopped half way again and again; nobody damaged it for 190 seconds and the fight ended at the script timeout.
// The bot that cannot get closer by path walks straight at the add instead, in stages, until it can fight.
constexpr float RANGED_FIRING_YARDS = 35.0f;  // a caster that sees the add within this casts from where it stands
constexpr float MELEE_STOP_YARDS = 2.5f;      // centre to centre, inside any melee range
constexpr int APPROACH_MAX_HOPS = 4;          // straight hops per add; then the add counts as unreachable for a while
constexpr float RANGED_HOP_STOP_YARDS[APPROACH_MAX_HOPS] = {20.0f, 10.0f, 4.0f, MELEE_STOP_YARDS};
// The straight hop ends this far short of the add, so a platform edge between them is not walked over for nothing.
constexpr float HOP_ARRIVED_SLACK_YARDS = 1.0f;

// True when the bot can fight the add from where it stands: a melee bot in melee range, a ranged bot in sight within
// RANGED_FIRING_YARDS.
constexpr bool InAttackRange(bool ranged, bool inMeleeRange, bool inSight, float distance)
{
    return ranged ? (inSight && distance <= RANGED_FIRING_YARDS) : inMeleeRange;
}

// Where the next straight hop ends, as yards from the add (a melee bot always goes to contact).
constexpr float HopStopYards(bool ranged, int hops)
{
    if (!ranged)
        return MELEE_STOP_YARDS;
    return RANGED_HOP_STOP_YARDS[hops < 0 ? 0 : (hops >= APPROACH_MAX_HOPS ? APPROACH_MAX_HOPS - 1 : hops)];
}

// The hop to take next, as a stage number (0 .. APPROACH_MAX_HOPS - 1), or -1 when there is none. `hops` is how many stages
// are used up. A ranged bot skips the stages that would bring it less than MIN_HOP_GAIN_YARDS nearer (a hop of two yards
// only costs a stall window); the last stage, and the single stage of a melee bot, goes on any gain past the slack.
constexpr float MIN_HOP_GAIN_YARDS = 4.0f;

constexpr int HopStage(bool ranged, int hops, float distance)
{
    for (int stage = hops < 0 ? 0 : hops; stage < APPROACH_MAX_HOPS; ++stage)
    {
        float const stop = HopStopYards(ranged, stage);
        bool const last = !ranged || stage == APPROACH_MAX_HOPS - 1;
        float const needed = last ? HOP_ARRIVED_SLACK_YARDS : MIN_HOP_GAIN_YARDS;
        if (distance - stop > needed)
            return stage;
    }
    return -1;
}

// BT-899 review: one hop is at most this long (a longer way is walked in several hops, each after a look at the ground), and
// the ground at its landing must lie where the line from the bot to the add puts it, within these yards (1.5 near the add,
// where the add's own level is known; there is no fall back to the add's level: a bot has no gravity on a spline).
constexpr float HOP_MAX_YARDS = 25.0f;
constexpr float HOP_GROUND_TOLERANCE_YARDS = 3.0f;
constexpr float HOP_NEAR_GROUND_TOLERANCE_YARDS = 1.5f;
constexpr float HOP_NEAR_ADD_YARDS = 6.0f;

// The point `stopYards` from the add on the line to the bot, or `maxHopYards` from the bot when that is nearer. False when
// the bot is already that close to the stop (plus the slack).
inline bool HopPoint(float botX, float botY, float addX, float addY, float stopYards, float& outX, float& outY,
                     float maxHopYards = HOP_MAX_YARDS)
{
    float const dx = botX - addX;
    float const dy = botY - addY;
    float const distance = std::sqrt(dx * dx + dy * dy);
    if (distance <= stopYards + HOP_ARRIVED_SLACK_YARDS)
        return false;
    if (distance - stopYards > maxHopYards)
    {
        outX = botX - dx / distance * maxHopYards;
        outY = botY - dy / distance * maxHopYards;
        return true;
    }
    outX = addX + dx / distance * stopYards;
    outY = addY + dy / distance * stopYards;
    return true;
}

// Where the ground should be at the landing, on the straight line from the bot's height to the add's.
inline float ExpectedHopZ(float botZ, float addZ, float botToAddYards, float botToLandingYards)
{
    float const share = botToAddYards > 0.01f ? std::min(1.0f, botToLandingYards / botToAddYards) : 1.0f;
    return botZ + (addZ - botZ) * share;
}

// The ground found at the landing fits when it is near the expected height; none found never fits.
inline bool GroundFitsHop(bool groundFound, float groundZ, float expectedZ, float landingToAddYards)
{
    if (!groundFound)
        return false;
    float const tolerance = landingToAddYards <= HOP_NEAR_ADD_YARDS ? HOP_NEAR_GROUND_TOLERANCE_YARDS : HOP_GROUND_TOLERANCE_YARDS;
    return std::fabs(groundZ - expectedZ) <= tolerance;
}

// Wet at the landing and dry where the add stands: the hop would walk into the pool.
constexpr bool LandsInWater(bool landingWet, bool addWet) { return landingWet && !addWet; }

// What a straight hop came to. After a stalled walk only the last two shelve the add (it goes behind the others for 20 s):
// a droplet, or a bot that cannot move for a moment (rooted, stunned, casting), has hops left, so the walk by path goes on.
enum class HopResult : uint8_t
{
    Hopped,
    NotApplicable,  // not a water, vehicle, flying, or the bot cannot move now
    Exhausted,      // no stage left, or the bot is already as near as the stage ends
    Refused         // a safety check said no (ground, liquid, sight, hazard)
};

constexpr bool ShelveAfterStall(HopResult result)
{
    return result == HopResult::Exhausted || result == HopResult::Refused;
}

// A Corrupt Living Water that stands idle (it evaded, nobody is its victim) chases whoever hits it first. Out of its
// reach that is an evade and a full health bar five seconds later, so the tank opens: in melee range of it. The others wait
// for him while one stands there, for at most OPENER_WAIT_MS (a dead or lost tank must not freeze the fight).
constexpr uint32_t OPENER_WAIT_MS = 12000;

constexpr bool OpenerMayAttack(bool botIsTank, bool addHasVictim, bool tankKnown, bool tankInMeleeRange, uint32_t waitedMs)
{
    return botIsTank || addHasVictim || !tankKnown || tankInMeleeRange || waitedMs >= OPENER_WAIT_MS;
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
