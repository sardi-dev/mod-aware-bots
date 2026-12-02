/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_DESTINATION_AREA_POLICY_H
#define AWARE_BOTS_DESTINATION_AREA_POLICY_H

#include <cstddef>
#include <cstdint>
#include <unordered_set>
#include <vector>

// The travel caches need the area of about 600 flight master and innkeeper spawns at startup. Map::GetAreaId gets it only by
// creating the spawn's grid, which loads the terrain, the vmap tile and the navmesh tile (884 MB at the peak, 16.5 s;
// BT-823). The area needs the terrain file and the vmap tile only, so the module reads those two itself and drops them again.
// What follows is the part of Map::GetAreaInfo and Map::GetAreaFlag that decides, written without game types so a test can pin
// it, and the plan that proves at startup that the two lookups agree.
namespace DestinationArea
{
// Map::GetAreaInfo drops a model hit when the model's ground lies below the terrain and the object stands on that terrain (or
// less than 2 yards under it): the model is then buried, and the point is in the open. The same 2 yard allowance the core
// takes from its height lookup.
inline bool TerrainHidesModel(float z, float terrainHeight, float modelGroundZ)
{
    return z + 2.0f > terrainHeight && terrainHeight > modelGroundZ;
}

// Map::GetAreaFlag: a model area, when the point is inside one, wins over the terrain's own area flag. A model area whose
// flag is 0 still wins (the map's default area then applies), as in the core.
inline uint16_t PickAreaFlag(bool haveModelArea, uint16_t modelAreaBit, uint16_t terrainAreaBit)
{
    return haveModelArea ? modelAreaBit : terrainAreaBit;
}

// Which spawns the full lookup is run on to compare. The first `firstCount` spawns, and one spawn per zone whose area came
// from a model, because a city (Undercity, Dalaran) or an inn is where the two lookups could differ; spawns on plain terrain
// all go through the same terrain table.
class CheckPlan
{
public:
    explicit CheckPlan(uint32_t firstCount) : _firstCount(firstCount) {}

    // `index` counts the spawns in the order they are asked for, `zoneKey` names the map and zone of the answer.
    bool Wants(uint32_t index, bool fromModel, uint64_t zoneKey)
    {
        bool const newModelZone = fromModel && _modelZones.insert(zoneKey).second;
        return index < _firstCount || newModelZone;
    }

private:
    uint32_t _firstCount;
    std::unordered_set<uint64_t> _modelZones;
};

struct Mismatch
{
    uint32_t spawn;
    uint32_t fullArea;
    uint32_t quickArea;
};

// What the comparison found. Only the first few differences are kept for the log; the count is kept for all.
class Tally
{
public:
    static constexpr std::size_t KEPT = 12;

    void Record(uint32_t spawn, uint32_t fullArea, uint32_t quickArea)
    {
        ++_compared;
        if (fullArea == quickArea)
            return;

        ++_mismatches;
        if (_first.size() < KEPT)
            _first.push_back({spawn, fullArea, quickArea});
    }

    uint32_t Compared() const { return _compared; }
    uint32_t Mismatches() const { return _mismatches; }
    std::vector<Mismatch> const& First() const { return _first; }

    // One difference is enough to stop trusting the quick lookup: the caller then uses the full lookup for every spawn.
    bool Trusted() const { return _mismatches == 0; }

private:
    uint32_t _compared = 0;
    uint32_t _mismatches = 0;
    std::vector<Mismatch> _first;
};
}  // namespace DestinationArea

#endif
