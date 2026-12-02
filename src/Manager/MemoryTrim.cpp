/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "MemoryTrim.h"

#include "Config.h"
#include "Log.h"
#include "MemoryTrimPolicy.h"
#include "Timer.h"

#include <fstream>
#include <sstream>
#include <string>

#if defined(__GLIBC__)
#include <malloc.h>
#endif

namespace
{
    MemoryTrimPolicy::Timer sTimer;

    uint32 FirstMinutes()
    {
        static uint32 const minutes = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.MemoryTrim.FirstMinutes",
                                                                       int32(MemoryTrimPolicy::DEFAULT_FIRST_MINUTES)));
        return minutes;
    }

    uint32 IntervalMinutes()
    {
        static uint32 const minutes = uint32(sConfigMgr->GetIntDefault("AiPlayerbot.MemoryTrim.IntervalMinutes",
                                                                       int32(MemoryTrimPolicy::DEFAULT_INTERVAL_MINUTES)));
        return minutes;
    }

    uint32 ResidentMiB()
    {
        std::ifstream file("/proc/self/status");
        std::stringstream text;
        text << file.rdbuf();
        return MemoryTrimPolicy::RssMiBFromStatus(text.str());
    }
}

void MemoryTrim::Update(uint32 diff)
{
#if defined(__GLIBC__)
    if (!MemoryTrimPolicy::Due(sTimer, diff, FirstMinutes(), IntervalMinutes()))
        return;

    // The world scripts run after the map threads finished their update, so no map thread is allocating meanwhile.
    {
        std::ifstream file("/proc/self/status");
        std::stringstream text;
        text << file.rdbuf();
        uint32 const swapped = MemoryTrimPolicy::SwapMiBFromStatus(text.str());
        if (swapped > MemoryTrimPolicy::SWAP_SKIP_MIB)
        {
            SF_LOG_INFO("playerbots", "[MEM] malloc_trim skipped: %u MiB swapped out", swapped);
            return;
        }
    }
    uint32 const before = ResidentMiB();
    uint32 const startedAt = getMSTime();
    malloc_trim(0);
    uint32 const tookMs = GetMSTimeDiffToNow(startedAt);
    SF_LOG_INFO("playerbots", "%s", MemoryTrimPolicy::Line(before, ResidentMiB(), tookMs).c_str());
#else
    (void)diff;
#endif
}
