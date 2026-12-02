/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_FAR_TRIP_BOOK_H
#define AWARE_BOTS_FAR_TRIP_BOOK_H

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <tuple>

#include "QuestRetryPolicy.h"

// BT-787: a shared memory of far hand-in trips that cannot reach their ender. The retry book of one bot keeps that bot
// off a failed quest for ten minutes to three hours, but 300 bots each proved the same road closed on their own: in the
// 9.5 hours after build 70, 82 ender spawns had three or more failed trips and no hand-in, and Thassarian alone took 56
// give-ups over 61 trips (Gidwin Goldbraids 24 of 27, Nyse 16 of 19). A far trip (FarHandInPolicy.h) that fails because
// the bot could not get there counts against the ender's spawn; after FAIL_LIMIT of them with no far hand-in between,
// no bot starts a far trip to that spawn for CLOSE_MS (the retry book's three hours for a road that does not work).
// A hand-in from a far trip clears the count, and the first trip after the closure is a try: one more failure closes it
// again. Near trips are never held, so bots that stand by the ender still hand in. Replayed on the log of that run the
// rule held back 217 of the 788 failed far trips (17 hours of play) and 3 of the 18 hand-ins.
// Pure and not thread safe: the caller holds a lock.
namespace FarTripBook
{
constexpr uint32_t FAIL_LIMIT = 3;
constexpr uint32_t CLOSE_MS = 3 * 60 * 60 * 1000;
constexpr size_t MAX_ENTRIES = 1024;

// The reason texts a far trip ends with when the bot could not reach the ender; a slow trip ("out of time") and an
// ender that was not at its spawn say nothing about the road.
inline bool CountsAsUnreachable(char const* why)
{
    return QuestRetryPolicy::IsStuckReason(why) ||
           (why && !std::strcmp(why, QuestRetryPolicy::NO_ROUTE_TO_CONTINENT));
}

// BT-830: a trip that started before its ender's spawn was closed goes on until its own clock runs out, and a bot is
// active a tenth to a quarter of the time, so it holds the trip for hours of play. In the build 72 log 20 trips ended
// after the closure of the ender they had started toward before it (Thassarian 6, Nyse 4; one ran 2 hours from its start
// to its end), while no trip started to an ender after all its spawns were closed. A far trip still far from its ender
// (or on another map) ends when the spawn is closed; a bot that came within the far distance is on a near trip, which the
// book never holds.
inline bool InFlightMustEnd(bool bookOn, bool startedFar, bool closed, float yardsLeft, bool otherMap, float farYards)
{
    return bookOn && startedFar && closed && (otherMap || yardsLeft >= farYards);
}

struct Key
{
    bool gameObject = false;
    uint32_t spawnId = 0;

    bool operator<(Key const& o) const { return std::tie(gameObject, spawnId) < std::tie(o.gameObject, o.spawnId); }
};

class Book
{
public:
    // True while no far trip to this spawn may start.
    bool Closed(uint32_t now, Key const& key) const
    {
        auto const itr = m_entries.find(key);
        return itr != m_entries.end() && itr->second.closedMs && uint32_t(now - itr->second.closedMs) < CLOSE_MS;
    }

    // True when this failure closed the spawn (the caller logs it once).
    bool NoteFailure(uint32_t now, Key const& key)
    {
        if (m_entries.size() >= MAX_ENTRIES && m_entries.find(key) == m_entries.end())
            MakeRoom(now);
        Entry& e = m_entries[key];
        if (e.closedMs)
        {
            if (uint32_t(now - e.closedMs) < CLOSE_MS)
            {
                // A trip that started before the closure ended after it: no count, no longer closure.
                return false;
            }
            e.closedMs = 0;
            e.fails = FAIL_LIMIT - 1;
        }
        else if (e.fails && uint32_t(now - e.lastMs) >= CLOSE_MS)
        {
            e.fails = 0;
        }
        ++e.fails;
        e.lastMs = now ? now : 1;
        if (e.fails < FAIL_LIMIT)
            return false;
        e.closedMs = now ? now : 1;
        return true;
    }

    void NoteSuccess(Key const& key) { m_entries.erase(key); }

    uint32_t Fails(Key const& key) const
    {
        auto const itr = m_entries.find(key);
        return itr == m_entries.end() ? 0 : itr->second.fails;
    }

    size_t Size() const { return m_entries.size(); }

private:
    struct Entry
    {
        uint32_t fails = 0;
        uint32_t lastMs = 0;
        uint32_t closedMs = 0;  // 0 = open
    };

    // Entries whose count or closure is older than CLOSE_MS go first; when all are live, the oldest one goes.
    void MakeRoom(uint32_t now)
    {
        for (auto itr = m_entries.begin(); itr != m_entries.end();)
        {
            if (uint32_t(now - itr->second.lastMs) >= CLOSE_MS)
                itr = m_entries.erase(itr);
            else
                ++itr;
        }
        if (m_entries.size() < MAX_ENTRIES)
            return;
        auto oldest = m_entries.begin();
        for (auto itr = m_entries.begin(); itr != m_entries.end(); ++itr)
            if (uint32_t(now - itr->second.lastMs) > uint32_t(now - oldest->second.lastMs))
                oldest = itr;
        m_entries.erase(oldest);
    }

    std::map<Key, Entry> m_entries;
};
}  // namespace FarTripBook

#endif
