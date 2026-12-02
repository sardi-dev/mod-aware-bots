/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_FAR_TRIP_FLIGHT_POLICY_H
#define AWARE_BOTS_FAR_TRIP_FLIGHT_POLICY_H

#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "FarHandInPolicy.h"

// BT-791: a far quest hand-in trip (FarHandInPolicy.h: 2,000 yd or more, or another continent) starts only when a flight
// path the bot already knows covers it. Build 71 (500 random bots, first hour) ended 94 of 96 far trips without a
// hand-in; a player does not set out on a 3,000 yd walk through zones he has never flown over, he waits until he has
// levelled toward the ender or has found the flight path. No hand-outs: only nodes in the bot's own taxi mask count, and
// the bot pays its fares as a player does. Behind AiPlayerbot.QuestFarTripsNeedFlightPath (default 0, owner decision of
// 2026-12-01: on only if build 72 does not bring far-trip failures under 60 percent).
//
// "Covered" on the bot's own continent: a known node within ENDER_NODE_YARDS of the ender, a known node the bot can start
// from (within START_NODE_YARDS of it, or on its way: up to WAY_MAX_YARDS off, a detour of at most WAY_DETOUR_YARDS), and a chain
// of known nodes between the two (the flight network, a hop needs its target known). To another continent the route of
// boats and zeppelins is the travel code's own answer (RoamTransport::CrossMapRouteKnown, asked before this rule); this
// rule adds the known node near the ender on the far side, from which the last leg is a flight.
namespace FarTripFlightPolicy
{
// A node this close to the ender is where the last leg of the trip ends.
constexpr float ENDER_NODE_YARDS = 400.0f;
// A node this close to the bot is where the trip starts: the bot's own quest search looks 1,500 yd around.
constexpr float START_NODE_YARDS = 1500.0f;
// A node farther from the bot than START_NODE_YARDS, up to WAY_MAX_YARDS, is "on its way" when walking to it and from it to
// the ender is at most WAY_DETOUR_YARDS longer than the straight line. Beyond WAY_MAX_YARDS the walk to the node is a far
// trip of its own.
constexpr float WAY_DETOUR_YARDS = 400.0f;
constexpr float WAY_MAX_YARDS = 2000.0f;
// An answer stays for this long (quest clock), or until the bot has moved MEMO_MOVE_YARDS: the taxi mask changes only when
// the bot meets a flight master, and the lookup walks the flight network.
constexpr uint32_t MEMO_MS = 5 * 60 * 1000;
constexpr float MEMO_MOVE_YARDS = 300.0f;
// One entry per ender spot; a bot with more than this many completed quests with far enders starts over.
constexpr size_t MEMO_MAX_ENTRIES = 8;

// A taxi node the bot's faction can fly from, on one continent.
struct Node
{
    uint32_t id = 0;
    float x = 0.0f;
    float y = 0.0f;
};

inline float Dist2d(float ax, float ay, float bx, float by)
{
    float const dx = ax - bx;
    float const dy = ay - by;
    return std::sqrt(dx * dx + dy * dy);
}

// A node the trip can start from: near the bot, or near the line to the ender and not behind the bot.
inline bool CanStartFrom(Node const& node, float botX, float botY, float enderX, float enderY)
{
    float const toNode = Dist2d(botX, botY, node.x, node.y);
    if (toNode <= START_NODE_YARDS)
        return true;
    float const direct = Dist2d(botX, botY, enderX, enderY);
    return toNode <= WAY_MAX_YARDS && toNode < direct && toNode + Dist2d(node.x, node.y, enderX, enderY) - direct <= WAY_DETOUR_YARDS;
}

// True when a known node lies within ENDER_NODE_YARDS of the ender. nodes: the usable nodes of the ender's continent.
template <typename Known>
inline bool EnderNodeKnown(std::vector<Node> const& nodes, float enderX, float enderY, Known known)
{
    for (Node const& node : nodes)
        if (Dist2d(node.x, node.y, enderX, enderY) <= ENDER_NODE_YARDS && known(node.id))
            return true;
    return false;
}

// Same continent: a known start node and a known node by the ender are joined by known nodes. neighbours(id) is the list of
// nodes one flight from id (a static table); a hop is taken only to a known node.
template <typename Known, typename Neighbours>
inline bool SameMapCovered(std::vector<Node> const& nodes, float botX, float botY, float enderX, float enderY, Known known,
                           Neighbours neighbours)
{
    std::unordered_map<uint32_t, bool> isGoal;
    bool anyGoal = false;
    for (Node const& node : nodes)
        if (Dist2d(node.x, node.y, enderX, enderY) <= ENDER_NODE_YARDS && known(node.id))
        {
            isGoal[node.id] = true;
            anyGoal = true;
        }
    if (!anyGoal)
        return false;

    std::vector<uint32_t> open;
    std::unordered_map<uint32_t, bool> seen;
    for (Node const& node : nodes)
        if (known(node.id) && CanStartFrom(node, botX, botY, enderX, enderY))
        {
            if (isGoal.count(node.id))
                return true;
            seen[node.id] = true;
            open.push_back(node.id);
        }
    while (!open.empty())
    {
        uint32_t const current = open.back();
        open.pop_back();
        for (uint32_t const next : neighbours(current))
        {
            if (seen.count(next) || !known(next))
                continue;
            if (isGoal.count(next))
                return true;
            seen[next] = true;
            open.push_back(next);
        }
    }
    return false;
}

// True when the far hand-in waits for a flight path: the switch is on, the trip is far and no known flight path covers it.
// covered is asked only when the other conditions hold (it walks the flight network).
template <typename Covered>
// A full quest log (FarHandInPolicy::FULL_LOG_QUESTS) tries the trip anyway, as the deferral does, so a bot never keeps
// a log of far hand-ins it cannot reach (owner, 2026-12-01).
inline bool WaitsForFlightPath(bool enabled, float dist, bool crossMap, uint32_t questsInLog, float farYards, Covered covered)
{
    if (!enabled || !FarHandInPolicy::IsFar(dist, crossMap, farYards) || questsInLog >= FarHandInPolicy::FULL_LOG_QUESTS)
        return false;
    return !covered();
}

// One remembered answer of a bot for one ender spot.
struct Memo
{
    uint32_t atMs = 0;
    uint32_t map = 0;
    float x = 0.0f;
    float y = 0.0f;
    bool covered = false;
};

// The key of an ender spot: its continent and its position to the yard.
inline uint64_t MemoKey(uint32_t enderMap, float enderX, float enderY)
{
    int32_t const x = int32_t(std::lround(enderX));
    int32_t const y = int32_t(std::lround(enderY));
    return (uint64_t(enderMap) << 48) ^ (uint64_t(uint32_t(x) & 0xFFFFFFu) << 24) ^ uint64_t(uint32_t(y) & 0xFFFFFFu);
}

// True when the stored answer still holds for a bot standing at (map, x, y) at the quest clock now.
inline bool MemoFresh(Memo const& memo, uint32_t now, uint32_t map, float x, float y)
{
    return memo.atMs && memo.map == map && uint32_t(now - memo.atMs) < MEMO_MS &&
           Dist2d(memo.x, memo.y, x, y) <= MEMO_MOVE_YARDS;
}

// The answer for an ender spot, from the memo or from compute(), which is called when none is fresh and its answer is kept.
template <typename Compute>
inline bool CoveredMemo(std::unordered_map<uint64_t, Memo>& memos, uint32_t now, uint32_t map, float x, float y,
                        uint32_t enderMap, float enderX, float enderY, Compute compute)
{
    uint64_t const key = MemoKey(enderMap, enderX, enderY);
    auto const found = memos.find(key);
    if (found != memos.end() && MemoFresh(found->second, now, map, x, y))
        return found->second.covered;
    bool const covered = compute();
    if (memos.size() >= MEMO_MAX_ENTRIES && found == memos.end())
        memos.clear();
    Memo& memo = memos[key];
    memo.atMs = now ? now : 1;
    memo.map = map;
    memo.x = x;
    memo.y = y;
    memo.covered = covered;
    return covered;
}
}  // namespace FarTripFlightPolicy

#endif
