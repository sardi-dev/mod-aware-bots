/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_STAT_COUNTERS_H
#define AWARE_BOTS_GEAR_STAT_COUNTERS_H

#include <atomic>
#include <cstdint>

// Event counters of the gear sources (hand-in order, auction house, vendor buying, gear errand). Bots update on two map
// threads, so every counter is an atomic bumped with relaxed ordering; the [GEARSTAT] summary (Manager/GearStat.cpp) reads
// them on the world thread and prints the change since its last line.
namespace GearStat
{
struct Counters
{
    // Quest hand-in (QuestBacklogPolicy.h). A "pick" is one idle decision of one bot, so a bot that waits for a flight path
    // counts once per pick, not once per quest.
    std::atomic<uint64_t> handInGearRewardPicks{0};   // the picked hand-in trip pays a gear reward the bot can use
    std::atomic<uint64_t> flightWaitCappedPicks{0};   // a far hand-in no longer waits for a flight path (cap reached)
    std::atomic<uint64_t> staleQuestsDropped{0};      // completed quests with a far ender dropped after the days limit
};

inline Counters& Totals()
{
    static Counters counters;
    return counters;
}

inline void Bump(std::atomic<uint64_t>& counter)
{
    counter.fetch_add(1, std::memory_order_relaxed);
}
}  // namespace GearStat

#endif
