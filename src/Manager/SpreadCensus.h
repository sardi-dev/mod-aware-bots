/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 *
 * BT-824 (ADR 0036): where the random bots choose a destination, the choice leans mildly toward grids and zones that other
 * players already stand in, so the same number of bots loads fewer grids (about 10 MiB each) and keeps fewer player cells
 * active. This file holds the part that touches the game: the settings from the conf, the census of where the players stand,
 * and the pickers the travel code calls. The rules and the maths are in Utils/SpreadWeightPolicy.h.
 *
 * Cost: Update() runs on the world thread from RandomPlayerbotMgr::UpdateAIInternal, rebuilds the census at most every
 * 5 seconds (one pass over the online players, a few hundred hash increments), and does nothing at all while the switches
 * are off. A pick reads the shared census (one mutex hold to copy a pointer) and does one hash lookup per candidate.
 */
#ifndef _PLAYERBOT_SPREADCENSUS_H
#define _PLAYERBOT_SPREADCENSUS_H

#include "SpreadWeightPolicy.h"

#include "Common.h"

#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

class Player;
class WorldLocation;

namespace SpreadCensus
{
    // AiPlayerbot.SpreadWeighting.*, read once.
    SpreadWeight::Settings const& Settings();

    // World thread, self-throttled. Builds the census the pickers read.
    void Update();

    // The census of the last Update (empty before the first one). Safe from any thread.
    std::shared_ptr<SpreadWeight::Census const> Current();

    // The grid key of a position, the same grid cell the core loads (533 yards).
    uint64 GridKey(uint32 mapId, float x, float y);

    // Levels of the humans online as of the last Update; empty while AiPlayerbot.SpreadWeighting.ProtectHumanLevels is 0.
    std::vector<uint32> HumanLevels();

    // A weighted pick among destinations that all suit the bot's level (a grind spot or a camp hub): the index into `locs`.
    // With the switch off, a city draw or a protected level this is urand(0, size - 1), as the callers drew before.
    std::size_t PickLocation(Player* bot, std::vector<WorldLocation> const& locs, bool cityDraw);

    // A weighted pick among zones a flight may go to; `brackets[i]` is the level range of `zones[i]`. Same fallback.
    std::size_t PickZone(Player* bot, std::vector<uint32> const& zones,
                         std::vector<std::pair<uint32, uint32>> const& brackets, bool cityDraw);
}

#endif
