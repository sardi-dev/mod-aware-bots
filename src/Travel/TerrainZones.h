/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_TERRAIN_ZONES_H
#define AWARE_BOTS_TERRAIN_ZONES_H

#include "Define.h"

#include <array>
#include <shared_mutex>
#include <unordered_map>

class Map;

// The zone or area of a point without creating its grid. Map::GetZoneId runs Map::GetGrid, and on a grid nobody has
// loaded that is EnsureGridCreated: the .map terrain, the vmap tile with its models and the mmap tile with its links to
// the neighbouring tiles. At 800 bots one status pick that weighed far grind cells or quest givers spent 50 to 200 ms
// there (BT-951, [SLOWAI] "new rpg status update"), and the created grids then stayed in memory until they unloaded.
//
// This reads only the area table of the .map file (Map::LoadMap's file name), keeps 256 area flags per grid (512
// bytes) and drops the rest. It is Map::GetAreaFlag minus the WMO (vmap) override: same grid selection, same chunk
// index (GridMap::getArea), same fallback to MapEntry::linked_zone. A WMO whose area belongs to another zone (the
// Undercity under Tirisfal Glades) reads as the zone outside it, so ZoneIdAt asks the map itself when the grid is
// already loaded, where the exact lookup costs nothing, and this table only for grids nobody stands in.
// Started as the load-time TerrainAreaCache of TravelMgr.cpp (#703); shared and locked since BT-951 because the bots'
// map threads read it at once.
class TerrainZones
{
public:
    static TerrainZones& instance()
    {
        static TerrainZones instance;
        return instance;
    }

    uint16 AreaFlag(uint32 mapId, float x, float y);
    uint32 AreaId(uint32 mapId, float x, float y);
    uint32 ZoneId(uint32 mapId, float x, float y);

    // The exact Map::GetZoneId on a loaded grid, ZoneId on any other.
    uint32 ZoneIdAt(Map const* map, float x, float y, float z);

private:
    TerrainZones() = default;

    std::array<uint16, 256> const& Grid(uint32 mapId, uint32 gx, uint32 gy);

    std::shared_mutex _lock;
    // Entries are never erased, so a reference handed out stays valid while other grids are added.
    std::unordered_map<uint64, std::array<uint16, 256>> _grids;
};

#define sTerrainZones TerrainZones::instance()

#endif
