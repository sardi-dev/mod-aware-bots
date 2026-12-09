/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef AWARE_BOTS_BUG_SQUAD_ZONE_POLICY_H
#define AWARE_BOTS_BUG_SQUAD_ZONE_POLICY_H

#include <algorithm>
#include <cstdint>
#include <optional>
#include <set>
#include <vector>

namespace BugSquadZonePolicy
{
struct Zone
{
    std::uint32_t id, map, minLevel, maxLevel;
};

// A timeout records an attempted sweep, not verified quest completion.
inline bool Done(std::uint32_t elapsed, std::uint32_t minimum, std::uint32_t cap, bool questsKnown, bool questsRemain)
{
    return (cap && elapsed >= cap) || (questsKnown && !questsRemain && elapsed >= minimum);
}

// The lowest member sets the ceiling, so the whole team can work at its destination. After a sweep, only advance in
// level order; zones at the same level are ordered by id. No eligible next zone means wait for the team to level.
inline std::optional<Zone> Choose(std::vector<Zone> const& zones, std::uint32_t map,
                                  std::vector<std::uint32_t> const& levels, std::set<std::uint32_t> const& covered,
                                  std::optional<Zone> const& previous = std::nullopt)
{
    if (levels.empty())
        return std::nullopt;
    std::uint32_t const level = *std::min_element(levels.begin(), levels.end());
    std::optional<Zone> best;
    for (Zone const& zone : zones)
    {
        if (!zone.id || zone.map != map || !zone.minLevel || zone.minLevel > zone.maxLevel ||
            zone.minLevel > level || covered.count(zone.id))
            continue;
        if (previous && (zone.minLevel < previous->minLevel ||
            (zone.minLevel == previous->minLevel && zone.id <= previous->id)))
            continue;
        if (!best || (previous ? (zone.minLevel < best->minLevel ||
                        (zone.minLevel == best->minLevel && zone.id < best->id)) :
                       ((zone.maxLevel >= level) != (best->maxLevel >= level) ? zone.maxLevel >= level :
                        (zone.minLevel > best->minLevel || (zone.minLevel == best->minLevel && zone.id < best->id)))))
            best = zone;
    }
    return best;
}
}
#endif
