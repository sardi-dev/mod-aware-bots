/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_PLACEMENT_DANGER_POLICY_H
#define AWARE_BOTS_PLACEMENT_DANGER_POLICY_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <functional>
#include <unordered_map>

// A revived Alliance bot was placed beside the Horde flight master in Andorhal (level 90) and killed on sight
// (2026-12-06). Random placement now skips spots near static spawns that are hostile to the bot's team and kill on
// sight: guards and service NPCs of the other side, elites near the bot's level and creatures far above its band.

namespace PlacementDanger
{
struct Cell
{
    std::uint32_t map;
    int x;
    int y;
    bool operator==(Cell const& other) const { return map == other.map && x == other.x && y == other.y; }
};

struct CellHash
{
    std::size_t operator()(Cell const& cell) const
    {
        std::size_t h = std::hash<std::uint32_t>{}(cell.map);
        h ^= std::hash<int>{}(cell.x) + 0x9e3779b9u + (h << 6) + (h >> 2);
        h ^= std::hash<int>{}(cell.y) + 0x9e3779b9u + (h << 6) + (h >> 2);
        return h;
    }
};

struct Facts
{
    unsigned maxLevel = 0;
    bool guardOrService = false;
    bool elite = false;
    unsigned maxEliteLevel = 0;   // the elites' own level, so a low elite and a high normal mob are not read as one
};

using Cells = std::unordered_map<Cell, Facts, CellHash>;

inline Cell Key(std::uint32_t map, float x, float y)
{
    return {map, static_cast<int>(std::floor(x / 40.0f)), static_cast<int>(std::floor(y / 40.0f))};
}

inline void Add(Facts& facts, unsigned level, bool guardOrService, bool elite)
{
    facts.maxLevel = std::max(facts.maxLevel, level);
    facts.guardOrService |= guardOrService;
    facts.elite |= elite;
    if (elite)
        facts.maxEliteLevel = std::max(facts.maxEliteLevel, level);
}

// Levels below the bot at which an elite still counts: a grind spot beside elites far below the bot is fine.
constexpr unsigned ELITE_LEVEL_MARGIN = 3;

inline bool Unsafe(Facts const& facts, unsigned level)
{
    unsigned const bandTop = level / 10 * 10 + 9;
    bool const eliteNearLevel = facts.elite && facts.maxEliteLevel + ELITE_LEVEL_MARGIN >= level;
    return facts.guardOrService || eliteNearLevel || (facts.maxLevel && facts.maxLevel >= bandTop + 10);
}

inline bool UnsafeNearby(Cells const& cells, std::uint32_t map, float x, float y, unsigned level)
{
    Cell const center = Key(map, x, y);
    for (int dx = -1; dx <= 1; ++dx)
        for (int dy = -1; dy <= 1; ++dy)
        {
            auto const it = cells.find({map, center.x + dx, center.y + dy});
            if (it != cells.end() && Unsafe(it->second, level))
                return true;
        }
    return false;
}
}  // namespace PlacementDanger

#endif
