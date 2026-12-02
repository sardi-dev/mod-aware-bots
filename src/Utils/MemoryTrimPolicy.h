/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_MEMORY_TRIM_POLICY_H
#define AWARE_BOTS_MEMORY_TRIM_POLICY_H

#include <cstdint>
#include <cstdio>
#include <string>

// When the server hands freed heap back to the operating system (MemoryTrim.cpp calls malloc_trim).
//
// The worldserver frees a lot of memory that glibc keeps: the travel caches touch about 600 grids at startup (about 0.9 GB
// of navmesh, vmap and terrain at the peak, freed minutes later), and every grid a bot leaves is freed two minutes later
// while others load. With two arenas (MALLOC_ARENA_MAX) the freed chunks sit between live ones and are never returned by
// themselves. Heaptrack of 2026-12-01 (500 bots): the heap fell from 7.0 GB at the peak to 6.2 GB, while the process
// stayed at 6.86 GB resident plus swapped for the whole hour. A trim after the startup wave and then from time to time
// gives that memory back; it changes nothing the bots or players can see.
namespace MemoryTrimPolicy
{
constexpr uint32_t DEFAULT_FIRST_MINUTES = 10;     // after the startup grids expired and the bots are in
constexpr uint32_t DEFAULT_INTERVAL_MINUTES = 30;  // 0 trims once only
constexpr uint32_t MS_PER_MINUTE = 60 * 1000;

struct Timer
{
    uint64_t sinceStartMs = 0;
    uint64_t sinceLastMs = 0;
    bool firstDone = false;
};

// Called with every world tick's diff. True when a trim is due now (and the timer is restarted); firstMinutes 0 switches
// the whole thing off.
inline bool Due(Timer& timer, uint32_t diffMs, uint32_t firstMinutes, uint32_t intervalMinutes)
{
    if (!firstMinutes)
        return false;

    timer.sinceStartMs += diffMs;
    timer.sinceLastMs += diffMs;

    if (!timer.firstDone)
    {
        if (timer.sinceStartMs < uint64_t(firstMinutes) * MS_PER_MINUTE)
            return false;
    }
    else if (!intervalMinutes || timer.sinceLastMs < uint64_t(intervalMinutes) * MS_PER_MINUTE)
        return false;

    timer.firstDone = true;
    timer.sinceLastMs = 0;
    return true;
}

// "VmRSS:   4816000 kB" out of /proc/self/status, in MiB; 0 when the line is missing.
// VmSwap of /proc/self/status in MiB (0 when missing). A trim walks the free chunks, and swapped pages would be read
// back first: a long world-thread stall, so the trim waits while more than SWAP_SKIP_MIB is swapped out.
constexpr uint32_t SWAP_SKIP_MIB = 300;
inline uint32_t SwapMiBFromStatus(std::string const& status)
{
    size_t const at = status.find("VmSwap:");
    if (at == std::string::npos)
        return 0;

    unsigned long long kib = 0;
    if (std::sscanf(status.c_str() + at, "VmSwap: %llu", &kib) != 1)
        return 0;

    return uint32_t(kib / 1024);
}

inline uint32_t RssMiBFromStatus(std::string const& status)
{
    size_t const at = status.find("VmRSS:");
    if (at == std::string::npos)
        return 0;

    unsigned long long kib = 0;
    if (std::sscanf(status.c_str() + at, "VmRSS: %llu", &kib) != 1)
        return 0;

    return uint32_t(kib / 1024);
}

// The log line, e.g. "[MEM] malloc_trim: resident 4816 -> 4402 MiB (released 414 MiB) in 61 ms".
inline std::string Line(uint32_t beforeMiB, uint32_t afterMiB, uint32_t tookMs)
{
    uint32_t const released = beforeMiB > afterMiB ? beforeMiB - afterMiB : 0;
    char text[160];
    std::snprintf(text, sizeof(text), "[MEM] malloc_trim: resident %u -> %u MiB (released %u MiB) in %u ms", beforeMiB,
                  afterMiB, released, tookMs);
    return text;
}
}  // namespace MemoryTrimPolicy

#endif
