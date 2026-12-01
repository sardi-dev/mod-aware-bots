/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_MOVE_FAR_TRACE_H
#define AWARE_BOTS_MOVE_FAR_TRACE_H

#include <cstdint>

// BT-790: "path_type=-1" on a give-up line was read as "MoveFarTo never computed a path". The path type is written only
// by the route and cone branches; the leg branch (a trip over 200 yd), the direct branch (under 70 yd), the early
// returns and a running roam trip leave it at -1, so the number could not tell a bot that was never called from one
// that was walking legs. The trace names the exit MoveFarTo took last, and the give-up lines print it.
namespace MoveFarTrace
{
enum class Exit : uint8_t
{
    None = 0,         // MoveFarTo has not run since the destination was set
    InFlight,         // on a taxi
    RoamTrip,         // a travel-graph trip drove the move
    WaitingLastMove,  // the last move's wait (up to 5 s) was not over
    LetRunFinish,     // moving, last target more than 10 yd away
    StaleRunReset,    // flagged moving, position unchanged: the flag was cleared and the move recomputed
    StuckFail,        // the stuck rule ended a quest trip or teleported
    Direct,           // under 70 yd: straight move
    LongLeg,          // route leg of a far trip
    Route,            // smoothed route to the destination
    Cone,             // cone step
    NoMove            // nothing worked, returned false
};

constexpr char const* Name(Exit exit)
{
    switch (exit)
    {
        case Exit::None: return "none";
        case Exit::InFlight: return "flight";
        case Exit::RoamTrip: return "roamtrip";
        case Exit::WaitingLastMove: return "waiting";
        case Exit::LetRunFinish: return "running";
        case Exit::StaleRunReset: return "stale-reset";
        case Exit::StuckFail: return "stuck-fail";
        case Exit::Direct: return "direct";
        case Exit::LongLeg: return "leg";
        case Exit::Route: return "route";
        case Exit::Cone: return "cone";
        case Exit::NoMove: return "nomove";
    }
    return "none";
}
}  // namespace MoveFarTrace

#endif
