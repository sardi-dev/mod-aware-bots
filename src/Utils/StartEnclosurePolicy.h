/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_START_ENCLOSURE_POLICY_H
#define AWARE_BOTS_START_ENCLOSURE_POLICY_H

#include <cstdint>

// A race starting area that is closed on foot, left by a teleport the start quests give (BT-952). The gnome start in
// Gnomeregan (map 0, zone 5495, under Dun Morogh) joins nothing in the navmesh: the way out is "Teleport to Surface"
// (86278) to New Tinkertown. The level 1 to 5 camp and random-teleport hubs included its start position, so level 1
// bots of every race were sent in and stood there ("[UNSTUCK] ... closed pocket of 521 polygons", 4,455 lines from
// 2026-11-22 to 2026-12-07), and gnome bots with the Hearthstone bound there had no way out at all.
namespace StartEnclosurePolicy
{
    struct Enclosure
    {
        uint32_t mapId;
        uint32_t startAreaId;   // the playercreateinfo zone of the race start inside it
        float minX, maxX, minY, maxY, minZ, maxZ;   // the closed navmesh piece (tile 41_30), with a margin
        uint32_t exitSpell;     // the teleport the start quests give; its target position is the way out
    };

    // The pocket's polygons span x -5199 to -4907, y 658 to 932, z 264 to 291; the open Dun Morogh mesh above it starts
    // at z 382. The terrain reads Dun Morogh there and only the Gnomeregan model gives area 5495, so the stranded rule
    // matches the box, not the area.
    inline constexpr Enclosure ENCLOSURES[] = {
        {0, 5495, -5220.0f, -4890.0f, 640.0f, 950.0f, 250.0f, 300.0f, 86278},   // Gnomeregan: Teleport to Surface
    };

    // The exit teleport for a race start in (map, start area), 0 when it is none.
    inline uint32_t ExitSpellForStart(uint32_t mapId, uint32_t startAreaId)
    {
        for (Enclosure const& enclosure : ENCLOSURES)
            if (enclosure.mapId == mapId && enclosure.startAreaId == startAreaId)
                return enclosure.exitSpell;
        return 0;
    }

    // The exit teleport of the enclosure a point stands in, 0 when it is none.
    inline uint32_t ExitSpellAt(uint32_t mapId, float x, float y, float z)
    {
        for (Enclosure const& e : ENCLOSURES)
            if (e.mapId == mapId && x >= e.minX && x <= e.maxX && y >= e.minY && y <= e.maxY && z >= e.minZ &&
                z <= e.maxZ)
                return e.exitSpell;
        return 0;
    }

    // BT-960: a home bind inside an enclosure. 41 characters kept the gnome start bind (-4983, 878, 274), so every
    // Hearthstone put the bot back into the pocket BT-952 lets it out of (Ecink: level 1 after about 175 hours played).
    // Such a bot never uses the Hearthstone; the stranded rule takes the exit teleport instead.
    inline bool HearthLeadsInside(uint32_t bindMapId, float x, float y, float z)
    {
        return ExitSpellAt(bindMapId, x, y, z) != 0;
    }
}

#endif
