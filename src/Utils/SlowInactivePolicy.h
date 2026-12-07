/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_SLOW_INACTIVE_POLICY_H
#define AWARE_BOTS_SLOW_INACTIVE_POLICY_H

#include <algorithm>
#include <cstdint>
#include <vector>

// BT-946 (scaling plan 2026-12-07, stage 2.1): the core can update a socket bot in Slow activity, without the creature
// cells around it and with Player::Update once per interval (Map::Update). Only a bot that PlayerbotAI::AllowActive
// lets do nothing goes Slow: every active bot stays Full, whether a rule forces it (combat, a duel, an instance or
// battleground, a human in its zone or within the radius, a human group or master, a queue, a transport leg, a fast
// walk) or the rotation picked it, because the creatures and objects around a questing or grinding bot must keep
// updating (respawns, aggro, scripted quest spawns). A bot with a pet or a summon stays Full too: the core removes a pet
// left out of range, and a Slow bot's pet would not follow. No player can see a Slow bot.
namespace SlowInactivePolicy
{
// maps empty = every map.
inline bool Slow(bool enabled, std::vector<uint32_t> const& maps, uint32_t mapId, bool botControlled, bool active,
                 bool fighting, bool hasMinions)
{
    if (!enabled || !botControlled || active || fighting || hasMinions)
        return false;
    return maps.empty() || std::find(maps.begin(), maps.end(), mapId) != maps.end();
}
}  // namespace SlowInactivePolicy

#endif
