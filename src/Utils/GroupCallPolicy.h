/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GROUP_CALL_POLICY_H
#define AWARE_BOTS_GROUP_CALL_POLICY_H

#include <cstdint>
#include <mutex>
#include <unordered_set>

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
    if (!facts.inWorld)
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

// The calls whose repeat is held back while the first waits in the queue: a bot that asks to leave in two map ticks (the
// queue runs once per world tick, at most every 50 ms) must not say goodbye twice or build two parties. An invite or an
// answer to one re-reads the group state itself and is never held back.
enum class Kind : uint8_t
{
    Leave,
    Invite,
    Accept,
    Party,
    LeaveAfterMatch,
    Finder  // a change of the dungeon finder's state (a queue left); it re-reads the state itself
};

inline bool HeldBackWhilePending(Kind kind)
{
    return kind == Kind::Leave || kind == Kind::Party || kind == Kind::LeaveAfterMatch;
}

// Which bot has which held-back call in the queue. Map threads reserve, the world thread releases.
class PendingSet
{
public:
    // False when the same call of the same bot is already waiting.
    bool Reserve(uint32_t botLow, Kind kind)
    {
        std::lock_guard<std::mutex> guard(m_lock);
        return m_keys.insert(Key(botLow, kind)).second;
    }

    void Release(uint32_t botLow, Kind kind)
    {
        std::lock_guard<std::mutex> guard(m_lock);
        m_keys.erase(Key(botLow, kind));
    }

    bool Has(uint32_t botLow, Kind kind) const
    {
        std::lock_guard<std::mutex> guard(m_lock);
        return m_keys.count(Key(botLow, kind)) != 0;
    }

private:
    static uint64_t Key(uint32_t botLow, Kind kind) { return (uint64_t(botLow) << 8) | uint64_t(kind); }

    mutable std::mutex m_lock;
    std::unordered_set<uint64_t> m_keys;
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
        case Kind::Invite:
        case Kind::Finder:
            break;
    }
    return rules;
}
}  // namespace GroupCallPolicy

#endif
