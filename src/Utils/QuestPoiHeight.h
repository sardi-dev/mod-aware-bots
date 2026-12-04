/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_QUEST_POI_HEIGHT_H
#define AWARE_BOTS_QUEST_POI_HEIGHT_H

#include <algorithm>

// BT-926: the height of a quest POI. quest_poi_points has no z, so the bot reads the top terrain height at the point
// (Map::GetHeight from MAX_HEIGHT) and the water level there and takes the higher one. Where the terrain read finds
// nothing (inside a building, over a hole in the ground) GetHeight answers INVALID_HEIGHT, and the water level of a grid
// without liquid is the map file's default level (-500): the old max() then gave z = -500, and the bot walked to a point
// under the world. Build 80: two bots stood at (-1790,1427,-500) in Gilneas City for the hand-in of quest 14204 (Lorna
// Crowley stands at z 13 there). The water level only counts next to a valid terrain height (the rule of the grind cell
// landing, NewRpgBaseAction.cpp); without one the POI has no usable height and is skipped. Pure.
namespace QuestPoiHeight
{
// INVALID_HEIGHT of the core (Map.h); VMAP_INVALID_HEIGHT_VALUE (-200000) is below it.
constexpr float INVALID = -100000.0f;

// True with `z` set when the POI has a usable height.
inline bool Surface(float terrainTop, float waterLevel, float& z)
{
    if (terrainTop <= INVALID)
        return false;
    z = std::max(terrainTop, waterLevel);
    return true;
}
}  // namespace QuestPoiHeight

#endif
