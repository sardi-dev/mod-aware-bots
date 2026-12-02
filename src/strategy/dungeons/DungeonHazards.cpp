/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "DungeonHazards.h"

#include "Playerbots.h"

DungeonHazards::DungeonHazards(Player* bot)
{
    // CollectHazards answers nothing off its own map.
    MopTjs::CollectHazards(bot, tjs);
}
