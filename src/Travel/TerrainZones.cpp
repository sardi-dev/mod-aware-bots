/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TerrainZones.h"

#include "GridDefines.h"
#include "Map.h"
#include "World.h"

#include <cstdio>
#include <mutex>

uint16 TerrainZones::AreaFlag(uint32 mapId, float x, float y)
{
    // Map::GetGrid refuses out-of-world coordinates (#105/#435): the flag stays 0.
    if (!Skyfire::IsValidMapCoord(x, y))
        return 0;

    GridCoord const p = Skyfire::ComputeGridCoord(x, y);
    if (!p.IsCoordValid())
        return 0;

    uint32 const gx = (MAX_NUMBER_OF_GRIDS - 1) - p.x_coord;   // Map::GetGrid file indices
    uint32 const gy = (MAX_NUMBER_OF_GRIDS - 1) - p.y_coord;
    std::array<uint16, 256> const& areas = Grid(mapId, gx, gy);

    // GridMap::getArea's chunk index, verbatim.
    float const fx = 16 * (32 - x / SIZE_OF_GRIDS);
    float const fy = 16 * (32 - y / SIZE_OF_GRIDS);
    int const lx = int(fx) & 15;
    int const ly = int(fy) & 15;
    return areas[lx * 16 + ly];
}

// A flag of 0 falls back to the map's own area, as Map::GetAreaId does (MapEntry::linked_zone).
uint32 TerrainZones::AreaId(uint32 mapId, float x, float y)
{
    return Map::GetAreaIdByAreaFlag(AreaFlag(mapId, x, y), mapId);
}

uint32 TerrainZones::ZoneId(uint32 mapId, float x, float y)
{
    return Map::GetZoneIdByAreaFlag(AreaFlag(mapId, x, y), mapId);
}

uint32 TerrainZones::ZoneIdAt(Map const* map, float x, float y, float z)
{
    if (!map)
        return 0;
    if (Skyfire::IsValidMapCoord(x, y) && map->IsGridLoaded(x, y))
        return map->GetZoneId(x, y, z);
    return ZoneId(map->GetId(), x, y);
}

std::array<uint16, 256> const& TerrainZones::Grid(uint32 mapId, uint32 gx, uint32 gy)
{
    uint64 const key = (uint64(mapId) << 16) | (uint64(gx) << 8) | uint64(gy);
    {
        std::shared_lock<std::shared_mutex> read(_lock);
        auto itr = _grids.find(key);
        if (itr != _grids.end())
            return itr->second;
    }

    // Read the file outside the lock; two threads that miss the same grid both read it and the first insert wins.
    std::array<uint16, 256> areas;
    areas.fill(0);

    // Map::LoadMap's file name. A missing file loads as an empty GridMap (getArea -> 0), as in the core.
    char path[1024];
    snprintf(path, sizeof(path), "%smaps/%04u_%02u_%02u.map", sWorld->GetDataPath().c_str(), mapId, gx, gy);
    GridMap gridMap;
    if (gridMap.loadData(path))
    {
        // Sample each 16x16 chunk at its centre through GridMap::getArea, so the stored table is exactly what getArea
        // returns for any point of that chunk: fx = 16 * gx + lx + 0.5 inverts its formula.
        for (uint32 lx = 0; lx < 16; ++lx)
            for (uint32 ly = 0; ly < 16; ++ly)
            {
                float const x = (32.0f - (float(gx) + (float(lx) + 0.5f) / 16.0f)) * SIZE_OF_GRIDS;
                float const y = (32.0f - (float(gy) + (float(ly) + 0.5f) / 16.0f)) * SIZE_OF_GRIDS;
                areas[lx * 16 + ly] = gridMap.getArea(x, y);
            }
    }
    // ~GridMap frees the height, liquid and area buffers here; only the 512-byte table is kept.

    std::unique_lock<std::shared_mutex> write(_lock);
    return _grids.emplace(key, areas).first->second;
}
