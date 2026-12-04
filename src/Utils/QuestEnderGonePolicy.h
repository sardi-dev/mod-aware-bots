/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_QUEST_ENDER_GONE_POLICY_H
#define AWARE_BOTS_QUEST_ENDER_GONE_POLICY_H

#include <cstdint>

// BT-931 (owner, 2026-12-04: "after three hand-in POI visits with no ender visible, the bot abandons the completed quest
// like a player would"). A completed quest is never dropped by the retry book, so a bot whose quest's only ender is out of
// its sight for good walked back to the hand-in point every few hours forever. Build 80: three Gilneas bots stood on the
// hand-in point of 14098 "Evacuate the Merchant Square" 171 times in all; its ender stands there only in a phase the bots
// had already left (BT-927). A visit counts only when the bot stands at the quest's hand-in point, the data puts a spawn
// of an ender (creature or object, any phase) near it, and no ender is in the bot's sight, alive or dead: the ender
// belongs here and is not here for this bot. The hand-in point is a random point of the completion area, so without an
// ender spawn near it nothing is known (a big or offset area, a patrol); an ender that exists but is far away, or that
// the bot could not walk to, never counts either. Class and profession quests are never abandoned this way. The count
// lives with the quest's retry entry, which a hand-in or any progress clears; an abandoned quest stays held for
// GONE_HOLD_MS (wall clock) so a giver still in sight is not asked for it again at once (build 81 review). Pure.
namespace QuestEnderGonePolicy
{
constexpr uint32_t VISITS_TO_ABANDON = 3;
// The bot stands at the hand-in point (the walk to it ends within 10 yd).
constexpr float AT_POINT_YARDS = 15.0f;
// An ender spawn (data, any phase) this near the bot at the point says the ender belongs here.
constexpr float SPAWN_NEAR_YARDS = 60.0f;
// An ender this near the bot, in its sight, means it is here (a patrol may take it a way off its spawn).
constexpr float ENDER_SIGHT_YARDS = 100.0f;
// How long an abandoned quest is not taken again (wall clock; the book lives until the bot logs out or the server stops).
constexpr uint32_t GONE_HOLD_MS = 24u * 60 * 60 * 1000;

// A quest kept for a class or a profession (the trainer chains).
inline bool Exempt(uint32_t requiredClasses, uint32_t requiredSkill)
{
    return requiredClasses != 0 || requiredSkill != 0;
}

// The visit of a completed quest's hand-in point that found no ender: the bot stood there, an ender spawn is near it in
// the data, and the bot saw no ender.
inline bool EmptyVisit(bool complete, float yardsToPoint, bool enderSpawnNear, bool enderInSight)
{
    return complete && yardsToPoint >= 0.0f && yardsToPoint <= AT_POINT_YARDS && enderSpawnNear && !enderInSight;
}

// The stamp of an abandon at `nowMs` (never 0, which means "never").
inline uint32_t GoneStamp(uint32_t nowMs)
{
    return nowMs ? nowMs : 1;
}

// True while a quest abandoned at `goneAtMs` is held.
inline bool Gone(uint32_t goneAtMs, uint32_t nowMs)
{
    return goneAtMs && uint32_t(nowMs - goneAtMs) < GONE_HOLD_MS;
}

// Notes one empty visit in `visits` (the quest's count). True when the bot abandons the quest now.
inline bool NoteEmptyVisit(uint32_t& visits, bool exempt)
{
    if (exempt)
        return false;
    if (visits < VISITS_TO_ABANDON)
        ++visits;
    return visits >= VISITS_TO_ABANDON;
}
}  // namespace QuestEnderGonePolicy

#endif
