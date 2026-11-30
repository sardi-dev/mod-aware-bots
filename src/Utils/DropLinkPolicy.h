/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef _PLAYERBOT_DROPLINKPOLICY_H
#define _PLAYERBOT_DROPLINKPOLICY_H

namespace DropLinkPolicy
{
struct Point { float x, y, z; };
struct Link
{
    unsigned map;
    Point edge, landing;
    float edgeRadius, minHeight, leaderRadius;
};

// The navmesh does not connect the two floors of the shaft to Anub'arak.
constexpr Link LINKS[] = {{601, {523.2f, 581.3f, 666.8f}, {540.0f, 600.0f, 298.1f}, 8.0f, 100.0f, 200.0f}};

constexpr float FlatDistanceSquared(Point a, Point b)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y);
}

constexpr Link const* Find(unsigned map, Point bot, Point leader)
{
    for (Link const& link : LINKS)
        if (map == link.map && bot.z >= link.edge.z && leader.z <= link.edge.z - link.minHeight &&
            link.landing.z < link.edge.z &&
            FlatDistanceSquared(leader, link.landing) <= link.leaderRadius * link.leaderRadius)
            return &link;
    return nullptr;
}

constexpr bool AtEdge(Link const& link, Point bot)
{
    return FlatDistanceSquared(bot, link.edge) <= link.edgeRadius * link.edgeRadius;
}

constexpr bool MayFollow(bool inCombat, bool casting, bool looting)
{
    return !inCombat && !casting && !looting;
}

constexpr bool UseLink(bool noPath, bool incomplete) { return noPath || incomplete; }
}  // namespace DropLinkPolicy
#endif
