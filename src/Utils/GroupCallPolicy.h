/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GROUP_CALL_POLICY_H
#define AWARE_BOTS_GROUP_CALL_POLICY_H

#include <cstdint>
#include <mutex>
#include <set>
#include <tuple>

// The core's Group has no lock: a join, a leave, a disband, a new party or an answer to an invite changes the group's
// member list, the members' group pointers and the group's sent packets, and the other members (a human on the world
// thread, a bot of another map) read them meanwhile. Bot AI runs on the map update threads, so a group change it asks for
// is handed to the world thread (GroupCalls.h, which queues it on PlayerbotWorldThreadProcessor), where no map thread
// runs. These rules decide when the call is handed over, when a duplicate is held back and when the queued call finds the
// situation changed and drops itself. No game types here, so they are unit tested.
namespace GroupCallPolicy
{
// A map thread hands the call over when more than one map thread exists. With one map update thread the world thread
// waits for it (MapManager::Update), so nothing else touches a group while it runs and the call is made as it always was.
inline bool MustQueue(bool onWorldThread, uint32_t mapThreads)
{
    return !onWorldThread && mapThreads > 1;
}

// What the queued call needs to still hold when the world thread gets to it.
struct Rules
{
    bool needsInvite = false;      // the bot still has the group invite it was going to answer
    bool noOtherGroup = false;     // the bot may be in no group, or in the group it was in when it asked; not in another
    bool dropInCombat = false;
    bool dropInBattleground = false;
    bool dropInInstance = false;   // a dungeon or raid map (a battleground is its own rule)
    bool allowOutOfWorld = false;  // the work goes by guid and does not need the bot on a map
};

// What the world thread reads about the principal bot of a queued call.
struct Facts
{
    bool found = false;  // the guid still names an online player
    bool inWorld = false;
    bool inGroup = false;
    uint64_t groupGuid = 0;
    bool hasInvite = false;
    bool inCombat = false;
    bool inBattleground = false;
    bool inInstance = false;
};

enum class Drop : uint8_t
{
    None,
    Gone,           // logged out or deleted meanwhile
    NotInWorld,     // mid teleport or login
    NoInvite,       // the invite it was going to answer is gone
    OtherGroup,     // it sits in another group than the one it asked from
    InCombat,
    InBattleground,
    InInstance
};

// expectedGroup is the group guid the bot was in when the call was asked for, 0 when it was in none.
inline Drop Decide(Rules const& rules, uint64_t expectedGroup, Facts const& facts)
{
    if (!facts.found)
        return Drop::Gone;
    if (!facts.inWorld && !rules.allowOutOfWorld)
        return Drop::NotInWorld;
    if (rules.needsInvite && !facts.hasInvite)
        return Drop::NoInvite;
    if (rules.noOtherGroup && facts.inGroup && facts.groupGuid != expectedGroup)
        return Drop::OtherGroup;
    if (rules.dropInBattleground && facts.inBattleground)
        return Drop::InBattleground;
    if (rules.dropInInstance && facts.inInstance)
        return Drop::InInstance;
    if (rules.dropInCombat && facts.inCombat)
        return Drop::InCombat;
    return Drop::None;
}

inline char const* Describe(Drop drop)
{
    switch (drop)
    {
        case Drop::Gone:
            return "the bot logged out";
        case Drop::NotInWorld:
            return "the bot is not in the world";
        case Drop::NoInvite:
            return "the invite is gone";
        case Drop::OtherGroup:
            return "the bot is in another group now";
        case Drop::InCombat:
            return "the bot is in combat";
        case Drop::InBattleground:
            return "the bot is in a battleground";
        case Drop::InInstance:
            return "the bot is in a dungeon or raid";
        default:
            return "none";
    }
}

// The kinds of call. A call asked again by the same bot (for an invite: to the same player) while the first waits in the
// queue adds nothing: the queue runs once per world tick, at most every 50 ms, and a repeat would say a goodbye or an invite
// line twice, build a second party or answer the same invite twice.
enum class Kind : uint8_t
{
    Leave,
    Invite,
    Accept,
    Party,
    LeaveAfterMatch,
    Finder  // a change of the dungeon finder's state (a queue left); it re-reads the state itself
};

// A bot that left the world for a far teleport earlier in the same tick is not found by the world thread's lookup until it
// arrives. These calls wait for it (the queue is run again 50 ms later) instead of dropping: an unanswered invite stays
// pending for good, and a leave that was dropped keeps the bot in a group it was asked to leave. The wait is bounded.
constexpr uint32_t MAX_OUT_OF_WORLD_RETRIES = 100;

inline bool WaitsForWorld(Kind kind)
{
    return kind == Kind::Accept || kind == Kind::Leave || kind == Kind::LeaveAfterMatch;
}

inline bool ShouldRetry(Drop drop, Kind kind, uint32_t retriesSoFar)
{
    return drop == Drop::NotInWorld && WaitsForWorld(kind) && retriesSoFar < MAX_OUT_OF_WORLD_RETRIES;
}

// Which bot has which call in the queue (and, for an invite, to which player). Map threads reserve, the world thread
// releases.
class PendingSet
{
public:
    // False when the same call is already waiting.
    bool Reserve(uint32_t botLow, Kind kind, uint32_t other = 0)
    {
        std::lock_guard<std::mutex> guard(m_lock);
        return m_keys.insert(MakeKey(botLow, kind, other)).second;
    }

    void Release(uint32_t botLow, Kind kind, uint32_t other = 0)
    {
        std::lock_guard<std::mutex> guard(m_lock);
        m_keys.erase(MakeKey(botLow, kind, other));
    }

    bool Has(uint32_t botLow, Kind kind, uint32_t other = 0) const
    {
        std::lock_guard<std::mutex> guard(m_lock);
        return m_keys.count(MakeKey(botLow, kind, other)) != 0;
    }

private:
    using Key = std::tuple<uint32_t, uint32_t, uint8_t>;
    static Key MakeKey(uint32_t botLow, Kind kind, uint32_t other) { return Key(botLow, other, uint8_t(kind)); }

    mutable std::mutex m_lock;
    std::set<Key> m_keys;
};

// Per kind rules. A leave tolerates a bot that has no group any more (its own state is still reset, as before) but not one
// that joined another group since (it must not be pulled out of that). A party is built around a bot that is free: not in a
// fight, a battleground or a dungeon.
inline Rules RulesFor(Kind kind)
{
    Rules rules;
    switch (kind)
    {
        case Kind::Leave:
        case Kind::LeaveAfterMatch:
            rules.noOtherGroup = true;
            break;
        case Kind::Accept:
            rules.needsInvite = true;
            break;
        case Kind::Party:
            rules.dropInCombat = true;
            rules.dropInBattleground = true;
            rules.dropInInstance = true;
            break;
        case Kind::Finder:
            rules.allowOutOfWorld = true;
            break;
        case Kind::Invite:
            break;
    }
    return rules;
}
}  // namespace GroupCallPolicy

#endif
