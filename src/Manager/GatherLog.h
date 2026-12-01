/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * BT-779: the gathering counters and the hourly summary line. The line format and the counting rules are in
 * Utils/GatherSummaryPolicy.h; this file keeps the window under a lock (bots update on several map threads) and writes to the
 * server log. AiPlayerbot.GatherSummarySeconds (default 3600) is the window; 0 switches the line off.
 */

#ifndef _PLAYERBOT_GATHERLOG_H
#define _PLAYERBOT_GATHERLOG_H

#include "GatherSummaryPolicy.h"

class Player;

namespace GatherLog
{
    // A random bot gathered a node or skinned a corpse; its skill points since its last gather are counted too.
    void Count(Player* bot, GatherSummaryPolicy::Kind kind);

    // World thread, every update: writes the line when the window is up.
    void Update();
}

#endif
