/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_FAR_HAND_IN_POLICY_H
#define AWARE_BOTS_FAR_HAND_IN_POLICY_H

#include <cstdint>

// BT-786: when a random bot leaves its quests for a far hand-in. The hand-in trip (QuestHandInPolicy.h) came before
// every new pick, so a bot with quests still open around it dropped them for a walk of thousands of yards, or a sea
// voyage, to the ender of a breadcrumb ("Hero's Call: Western Plaguelands!", "Warchief's Command: Felwood!"). From
// 2026-12-01 01:30 to 11:08 (build 70, 500 random bots) 549 trips of 2,000 yd or more ended in 14 hand-ins (3 percent)
// and 259 trips to another continent in 4 (2 percent), and the 808 burnt about 75 hours of the bots' play; trips of
// under 500 yd ended in a hand-in 72 percent of the time, of 500 to 1,000 yd 40, of 1,000 to 2,000 yd 20. A player
// finishes the quests around him first and hands the far one in when he goes there, so a far trip waits while the bot
// has other quest work in reach.
namespace FarHandInPolicy
{
// A trip from this far is "far". The quest POI search of the bot itself looks 1,500 yd around, and the measured
// success drops from 20 percent (1,000 to 2,000 yd) to 3 percent here.
constexpr float FAR_YARDS = 2000.0f;
// A full quest log blocks new quests, so a bot with this many entries may not wait on the far one any longer.
constexpr uint32_t FULL_LOG_QUESTS = 20;

// A trip to another continent has no yard count (dist < 0): it is far by nature.
inline bool IsFar(float dist, bool crossMap, float farYards = FAR_YARDS)
{
    return crossMap || dist >= farYards;
}

// True when the far hand-in waits: the switch is on, the trip is far, the bot has other quest work in reach and its log
// still has room. otherWorkInReach is asked only when the other conditions hold (it walks the quest log).
template <typename OtherWork>
inline bool Defer(bool enabled, float dist, bool crossMap, uint32_t questsInLog, float farYards, OtherWork otherWorkInReach)
{
    if (!enabled || !IsFar(dist, crossMap, farYards) || questsInLog >= FULL_LOG_QUESTS)
        return false;
    return otherWorkInReach();
}

// The same bot and quest are logged at most this often when a far hand-in waits, so a bot that is asked every tick
// writes one line per half hour.
constexpr uint32_t DEFER_LOG_GAP_MS = 30 * 60 * 1000;

inline bool DeferLogDue(uint32_t lastMs, uint32_t now)
{
    return !lastMs || uint32_t(now - lastMs) >= DEFER_LOG_GAP_MS;
}
}  // namespace FarHandInPolicy

#endif
