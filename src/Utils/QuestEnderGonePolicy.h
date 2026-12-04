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
// had already left (BT-927). A visit counts only when the bot stands at the quest's hand-in point and no creature or
// object that ends the quest is in its sight around it, alive or dead: an ender that exists but is far away, or that the
// bot could not walk to, never counts, since the bot never stood at the point. Class and profession quests are never
// abandoned this way (a trainer's quest the bot may need later). The count lives with the quest's retry entry, which a
// hand-in or any progress clears. Pure.
namespace QuestEnderGonePolicy
{
constexpr uint32_t VISITS_TO_ABANDON = 3;
// The bot stands at the hand-in point (the walk to it ends within 10 yd).
constexpr float AT_POINT_YARDS = 15.0f;
// An ender this near the bot, in its sight, means the point is right and the hand-in just did not happen yet.
constexpr float ENDER_SIGHT_YARDS = 60.0f;

// A quest kept for a class or a profession (the trainer chains).
inline bool Exempt(uint32_t requiredClasses, uint32_t requiredSkill)
{
    return requiredClasses != 0 || requiredSkill != 0;
}

// The visit of a completed quest's hand-in point that found no ender: the bot stood there and saw none.
inline bool EmptyVisit(bool complete, float yardsToPoint, bool enderInSight)
{
    return complete && yardsToPoint >= 0.0f && yardsToPoint <= AT_POINT_YARDS && !enderInSight;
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
