/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_QUEST_BACKLOG_POLICY_H
#define AWARE_BOTS_QUEST_BACKLOG_POLICY_H

#include <cstdint>

// Gear audit of 2026-12-06: random bots of level 30 to 49 carried about 11 completed quests each that they never handed
// in (a log of 400 bots: 839 different quests, most of them breadcrumbs such as "Hero's Call: Thousand Needles!"), and
// the hand-in trips ended in a turn-in a third of the time (10,628 hand-ins against 22,400 give-ups in one log). Three
// rules, behind AiPlayerbot.QuestBacklog.Enable, work the backlog down without handing out anything: a bot still has to
// stand at an ender and turn the quest in to be paid.
//   1. A quest with a gear reward the bot can use counts as half the distance when the trip is picked (an upgrade is
//      worth a longer walk), nearby hand-ins stay first through the distance itself (QuestHandInPolicy::PickCandidate, GEAR_REWARD_DISTANCE_FACTOR).
//   2. The wait for a flight path (AiPlayerbot.QuestFarTripsNeedFlightPath) ends after FLIGHT_WAIT_HOURS: the quest had a
//      day to meet a flight master or a level that brings the ender closer; after that the bot tries the trip, and the
//      far-trip book (BT-787) shuts an ender that fails three times.
//   3. A quest completed for ABANDON_DAYS whose ender is far (QuestFarHandInYards or more, or on another continent) is
//      dropped like a player empties a log of old breadcrumbs. Class and profession quests are kept (as BT-931).
// "Completed since" is the unix time the bot's log first showed the quest complete; the module keeps it in the bot's own
// persisted event values (RandomPlayerbotMgr::SetValue), so a restart does not restart the clock.
namespace QuestBacklogPolicy
{
constexpr uint32_t SECONDS_PER_HOUR = 60 * 60;
constexpr uint32_t SECONDS_PER_DAY = 24 * SECONDS_PER_HOUR;

constexpr uint32_t DEFAULT_FLIGHT_WAIT_HOURS = 24;
constexpr uint32_t DEFAULT_ABANDON_DAYS = 3;

// Whole seconds between two unix times; 0 when `since` is unknown (0) or in the future.
constexpr uint32_t Age(uint32_t since, uint32_t now)
{
    return since && now > since ? now - since : 0;
}

// True when a quest completed at `since` has waited for a flight path as long as the cap allows. capHours 0 means no cap.
constexpr bool FlightWaitOver(uint32_t since, uint32_t now, uint32_t capHours)
{
    return capHours && since && Age(since, now) >= capHours * SECONDS_PER_HOUR;
}

// What the stale-quest rule needs to know about one completed quest.
struct StaleFacts
{
    uint32_t since = 0;
    uint32_t now = 0;
    // The ender stands QuestFarHandInYards or more away, or on another continent; false when no ender spawn is known at
    // all (the quest may be handed in some other way, so it is never judged far).
    bool enderFar = false;
    // A class or profession quest (QuestEnderGonePolicy::Exempt).
    bool exempt = false;
};

constexpr bool AbandonStale(StaleFacts const& facts, uint32_t abandonDays)
{
    return abandonDays && facts.since && facts.enderFar && !facts.exempt &&
           Age(facts.since, facts.now) >= abandonDays * SECONDS_PER_DAY;
}

// The key of a quest's "completed since" value in the bot's persisted event values.
inline char const* KeyPrefix()
{
    return "quest_done_";
}
}  // namespace QuestBacklogPolicy

#endif
