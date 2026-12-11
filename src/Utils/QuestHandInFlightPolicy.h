/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef AWARE_BOTS_QUEST_HAND_IN_FLIGHT_POLICY_H
#define AWARE_BOTS_QUEST_HAND_IN_FLIGHT_POLICY_H

#include <cstdint>
#include <functional>
#include <queue>
#include <unordered_map>
#include <unordered_set>
#include <vector>
#include <algorithm>

namespace QuestHandInFlightPolicy
{
enum class Walk { Complete, Incomplete, Unknown };
enum class Action { Walk, Fly, GiveUp };
enum class Reason { Disabled, DifferentMap, ShortWalk, NoRoute, Unaffordable, Flight };
struct Node { uint32_t id; float masterDistance; float enderDistance; };
struct Edge { uint32_t from; uint32_t to; uint32_t fare; };
struct Decision
{
    Action action = Action::Walk;
    Reason reason = Reason::NoRoute;
    float score = 0.0f;
    uint64_t fare = 0;
    std::vector<uint32_t> path;
};
constexpr float MIN_GAIN = 100.0f;

// Nodes are already known and faction usable. A negative master distance means no master.
inline Decision Decide(bool enabled, bool sameMap, float distance, float minDistance, float maxWalk,
                       Walk walk, uint64_t money, std::vector<Node> const& nodes, std::vector<Edge> const& edges)
{
    Decision result;
    if (!enabled) { result.reason = Reason::Disabled; return result; }
    if (!sameMap) { result.reason = Reason::DifferentMap; return result; }
    if (distance < minDistance && walk != Walk::Incomplete) { result.reason = Reason::ShortWalk; return result; }
    Node const* start = nullptr;
    for (Node const& n : nodes)
        if (n.masterDistance >= 0 && n.masterDistance <= maxWalk &&
            (!start || n.masterDistance < start->masterDistance)) start = &n;
    bool unaffordable = false;
    if (start)
    {
        using Step = std::pair<uint64_t, uint32_t>;
        std::priority_queue<Step, std::vector<Step>, std::greater<Step>> pending;
        std::unordered_map<uint32_t, uint64_t> cost;
        std::unordered_map<uint32_t, uint32_t> parent;
        std::unordered_set<uint32_t> known;
        std::unordered_map<uint32_t, std::vector<Edge>> outgoing;
        for (Node const& n : nodes) known.insert(n.id);
        for (Edge const& e : edges)
            if (e.fare && e.from != e.to && known.count(e.from) && known.count(e.to)) outgoing[e.from].push_back(e);
        cost[start->id] = 0;
        pending.push({0, start->id});
        while (!pending.empty())
        {
            auto const [price, id] = pending.top(); pending.pop();
            if (cost[id] != price) continue;
            for (Edge const& e : outgoing[id])
            {
                uint64_t const next = price + e.fare;
                auto const it = cost.find(e.to);
                if (it != cost.end() && it->second <= next) continue;
                cost[e.to] = next; parent[e.to] = id; pending.push({next, e.to});
            }
        }
        Node const* best = nullptr;
        for (Node const& n : nodes)
        {
            auto const it = cost.find(n.id);
            if (n.id == start->id || it == cost.end() || n.enderDistance + MIN_GAIN > distance) continue;
            if (it->second > money) { unaffordable = true; continue; }
            if (!best || n.enderDistance < best->enderDistance ||
                (n.enderDistance == best->enderDistance && it->second < cost[best->id])) best = &n;
        }
        if (best)
        {
            result.action = Action::Fly; result.reason = Reason::Flight;
            result.score = distance - best->enderDistance; result.fare = cost[best->id];
            for (uint32_t id = best->id; id != start->id; id = parent[id]) result.path.push_back(id);
            result.path.push_back(start->id); std::reverse(result.path.begin(), result.path.end());
            return result;
        }
    }
    result.reason = unaffordable ? Reason::Unaffordable : Reason::NoRoute;
    // An incomplete walk within the trusted distance is a partial path, not a guess: it gets closer, and the
    // stuck machinery judges the rest. Giving up here left flight-master hand-ins with no way in at all (the
    // ender is its own taxi node, so no flight can ever be selected for the last yards, BT-967).
    return result;
}
}
#endif
