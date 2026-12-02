#ifndef AWARE_BOTS_PATH_GATE_POLICY_H
#define AWARE_BOTS_PATH_GATE_POLICY_H

// BT-853 (BT-840, BT-846): MovementAction::MoveTo refused a walk with "no ground height or no path found near the spot"
// (Utgarde Keep proof run, build 74: the tank in sight of its mark at 37.7 and 49.4 yd, four lines, a 45 s hold each)
// and the line did not say which of the checks behind it said no. The gates are named here so the refusal text, the
// [PULL] and [CC] lines carry the one that did. The path type bits are those of the core's PathType (PathGenerator.h).
#include <cstdint>

namespace PathGatePolicy
{
constexpr uint32_t TYPE_NORMAL = 0x01;
constexpr uint32_t TYPE_SHORTCUT = 0x02;
constexpr uint32_t TYPE_INCOMPLETE = 0x04;
constexpr uint32_t TYPE_NOPATH = 0x08;
constexpr uint32_t TYPE_NOT_USING_PATH = 0x10;
constexpr uint32_t TYPE_SHORT = 0x20;

enum class Gate : uint8_t
{
    OPEN,                // the path may be walked
    NO_GROUND,           // no ground height at the destination: no path was asked for
    NOT_BUILT,           // the path generator built nothing (no type bit)
    NO_PATH,             // NOPATH: the navmesh has no way
    TOO_LONG,            // SHORT: the smooth path ran into the point limit
    NOT_A_WALK,          // neither NORMAL nor INCOMPLETE: a bare shortcut
    SHORTCUT_IN_WATER,   // a straight shortcut that starts or ends in liquid
    SHORTCUT_MAP,        // a straight shortcut on a map that never accepts one (Twin Peaks)
    SEGMENT_IN_AIR,      // a long segment runs more than 3 yd above the surface
    SEGMENT_UNDER_FLOOR, // a long segment runs more than 3 yd under a floor
    SEGMENT_IN_TERRAIN,  // a long segment runs through the terrain
};

// The gate the type bits alone close, or OPEN when they leave the path to the later checks.
constexpr Gate GateOfType(uint32_t type)
{
    // The core sets NOPATH and SHORT on their own (PathGenerator.cpp), so they come before the walk bits.
    if (type & TYPE_NOPATH)
        return Gate::NO_PATH;
    if (type & TYPE_SHORT)
        return Gate::TOO_LONG;
    if (type == 0)
        return Gate::NOT_BUILT;
    if (!(type & (TYPE_NORMAL | TYPE_INCOMPLETE)))
        return Gate::NOT_A_WALK;
    return Gate::OPEN;
}

constexpr char const* GateText(Gate gate)
{
    switch (gate)
    {
        case Gate::OPEN: return "open";
        case Gate::NO_GROUND: return "no ground height at the spot";
        case Gate::NOT_BUILT: return "no path built";
        case Gate::NO_PATH: return "navmesh has no way";
        case Gate::TOO_LONG: return "path too long";
        case Gate::NOT_A_WALK: return "bare shortcut";
        case Gate::SHORTCUT_IN_WATER: return "shortcut through water";
        case Gate::SHORTCUT_MAP: return "shortcut on a map that refuses it";
        case Gate::SEGMENT_IN_AIR: return "segment through the air";
        case Gate::SEGMENT_UNDER_FLOOR: return "segment under a floor";
        case Gate::SEGMENT_IN_TERRAIN: return "segment through the terrain";
    }
    return "?";
}

// The first candidate of the height search decides the line: its gate, or the missing ground when no height came back.
constexpr Gate RefusalGate(bool groundFound, Gate firstCandidate)
{
    return groundFound ? firstCandidate : Gate::NO_GROUND;
}
}  // namespace PathGatePolicy

#endif
