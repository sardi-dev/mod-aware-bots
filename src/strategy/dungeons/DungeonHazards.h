/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * BT-883: the ground shapes a dungeon strategy marks as harmful right now, asked by walks that choose a place to stand
 * (the healer's step into sight). A dungeon strategy that keeps such shapes adds its collector in DungeonHazards.cpp;
 * every other map answers "none".
 */

#ifndef _PLAYERBOT_DUNGEONHAZARDS_H
#define _PLAYERBOT_DUNGEONHAZARDS_H

#include <vector>

#include "MopTjsShared.h"

class Player;

class DungeonHazards
{
public:
    // Reads the live shapes of the bot's map (the shapes of an encounter that is not running are not collected).
    explicit DungeonHazards(Player* bot);

    bool Any() const { return !tjs.empty(); }
    // True when a point is inside a shape or within `margin` yards of one.
    bool Blocks(float x, float y, float margin) const { return MopTjs::InAnyHazard(tjs, x, y, margin); }

private:
    std::vector<MopTjs::Hazard> tjs;
};

#endif
