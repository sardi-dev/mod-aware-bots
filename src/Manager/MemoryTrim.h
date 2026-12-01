/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * Gives freed heap back to the operating system once after the startup wave and then every so often (policy and the
 * reasons in Utils/MemoryTrimPolicy.h). AiPlayerbot.MemoryTrim.FirstMinutes (default 10, 0 = off) and
 * AiPlayerbot.MemoryTrim.IntervalMinutes (default 30, 0 = once).
 */

#ifndef _PLAYERBOT_MEMORYTRIM_H
#define _PLAYERBOT_MEMORYTRIM_H

#include "Define.h"

namespace MemoryTrim
{
    // World thread, every update: trims when due and writes one INFO line with the resident size before and after.
    void Update(uint32 diff);
}

#endif
