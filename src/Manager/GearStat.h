/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * The "[GEARSTAT]" summary of the gear audit of 2026-12-06: how well the online random bots are dressed by level band of 10,
 * and what the gear sources did (Utils/GearStatCounters.h). Rules and formatting: Utils/GearStatPolicy.h.
 */

#ifndef MOD_AWARE_BOTS_GEARSTAT_H
#define MOD_AWARE_BOTS_GEARSTAT_H

#include "Define.h"

namespace GearStat
{
    // World thread, from the world script's update (after the map threads finished, so no bot is being changed). Prints the
    // summary every AiPlayerbot.GearStat.Minutes; does nothing when AiPlayerbot.GearStat.Enable is 0.
    void Update(uint32 diff);

    // The same lines at once, with the reason in the first line (shutdown); the interval counters restart from zero.
    void LogNow(char const* reason);
}

#endif
