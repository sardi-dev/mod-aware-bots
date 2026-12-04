#ifndef QUEST_RETRY_POLICY_H
#define QUEST_RETRY_POLICY_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <unordered_map>
#include <vector>

namespace QuestRetryPolicy
{
struct Failure
{
    uint32_t tries = 0;
    uint32_t at = 0;
    uint32_t zone = 0;
    uint32_t level = 0;
    // BT-381: how often the work on this quest failed because the bot could not get anywhere (stuck on the way, stood
    // still). Cleared with the entry when the quest advances or is handed in.
    uint32_t stuck = 0;
    // BT-931: visits to the quest's hand-in point that found no ender in sight (QuestEnderGonePolicy.h).
    uint32_t noEnderVisits = 0;
    // BT-931 review: when the bot abandoned the quest for a gone ender (wall clock, 0 = never); the quest is held.
    uint32_t goneAtMs = 0;
};
using Book = std::unordered_map<uint32_t, Failure>;

enum class QuestEvent { Accepted, Dropped, Progress, Rewarded };

inline void OnQuestEvent(Book& book, uint32_t questId, QuestEvent event)
{
    if (event == QuestEvent::Progress || event == QuestEvent::Rewarded)
        book.erase(questId);
}

inline bool Advanced(std::vector<uint32_t> const& before, std::vector<uint32_t> const& after)
{
    for (std::size_t i = 0; i < before.size() && i < after.size(); ++i)
        if (after[i] > before[i])
            return true;
    return false;
}

inline uint32_t Delay(uint32_t tries)
{
    return tries == 1 ? 10 * 60 * 1000u : tries == 2 ? 30 * 60 * 1000u : 2 * 60 * 60 * 1000u;
}

// BT-381: the reasons that mean the bot could not reach the place (the texts the trip failures log).
constexpr char const* STUCK_ON_THE_WAY = "stuck on the way";
constexpr char const* STOOD_STILL = "stood still";
constexpr char const* TRANSPORT_WALK_STALLED = "the walk to the transport stalled";
constexpr char const* TRANSPORT_WAIT_TIMED_OUT = "waiting for the transport timed out";
// BT-787: the far hand-in trip ended where the travel graph had no route to the ender's continent.
constexpr char const* NO_ROUTE_TO_CONTINENT = "no route to the ender's continent";

// BT-830: a far trip under way ended because the shared book closed its ender while the bot was on the road. The bot did
// not fail; the reason is not a stuck reason, so it adds nothing to the quest's stuck count.
constexpr char const* ENDER_CLOSED = "the road to the ender was closed";

inline bool IsStuckReason(char const* why)
{
    return why && (!std::strcmp(why, STUCK_ON_THE_WAY) || !std::strcmp(why, STOOD_STILL) ||
                   !std::strcmp(why, TRANSPORT_WALK_STALLED) || !std::strcmp(why, TRANSPORT_WAIT_TIMED_OUT));
}

// BT-924: the hand-in trips that end without moving say this spot is a trap for the bot when the bot could not get
// away from it: the stuck reasons, no route from here to the ender's continent (the route out of here is closed for
// this bot, as by a held route point), and the trip's time running out where it began. A road closed at the ender or an
// ender missing at its spawn says nothing about the spot. "out of time" is QuestHandInPolicy::StepName(Expired).
constexpr char const* TRIP_OUT_OF_TIME = "out of time";

inline bool IsSpotReason(char const* why)
{
    return IsStuckReason(why) || (why && (!std::strcmp(why, NO_ROUTE_TO_CONTINENT) || !std::strcmp(why, TRIP_OUT_OF_TIME)));
}

inline bool IsTransportWalkStall(char const* why)
{
    return why && (!std::strcmp(why, "walk-stall") || !std::strcmp(why, "taxi-walk-stall") ||
                   !std::strcmp(why, "portal-walk-stall") || !std::strcmp(why, "dock-walk-stall"));
}

// BT-381: a second failure of that kind on the same quest is no accident of the path (an island, a ledge, a closed
// road: Clynesa walked from Darnassus to Silithus 17 times in a day, Ocassa stood at one ledge ten times in four
// hours). The quest then waits 3 hours, and a walk into another zone does not release it, only a level does.
constexpr uint32_t STUCK_LONG_AFTER = 2;
constexpr uint32_t STUCK_DELAY_MS = 3 * 60 * 60 * 1000u;

inline bool Unreachable(Failure const& failure)
{
    return failure.stuck >= STUCK_LONG_AFTER;
}

inline uint32_t Delay(Failure const& failure)
{
    uint32_t const delay = Delay(failure.tries);
    return Unreachable(failure) && delay < STUCK_DELAY_MS ? STUCK_DELAY_MS : delay;
}

inline bool Wait(Failure const& failure, uint32_t now, uint32_t zone, uint32_t level)
{
    return failure.tries && (zone == failure.zone || Unreachable(failure)) && level == failure.level &&
        uint32_t(now - failure.at) < Delay(failure);
}

inline bool RecordFailure(Failure& failure, uint32_t now, uint32_t zone, uint32_t level, bool complete,
                          bool stuck = false)
{
    if (stuck)
        ++failure.stuck;
    if (failure.tries < 3)
        ++failure.tries;
    failure.at = now;
    failure.zone = zone;
    failure.level = level;
    return !complete && failure.tries >= 3;
}
}
#endif
