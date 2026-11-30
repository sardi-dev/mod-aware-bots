/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Role sheet tank.md: a bot behind a player leader in a five-player dungeon does not walk back to a corpse while the
 * group moves on. The Slave Pens proof run (2026-11-30, level 60 group, map 547) had three of four bots out of combat
 * 30 to 107 yd from the leader for a minute (+4:30 to +5:30): they kept a loot target picked within 15 yd of themselves
 * while the leader walked 100 yd down the main corridor, went back for the corpses of the last pull and gave up at 40 yd
 * ([LOOT] lines). 100 of 650 out of combat readings of the followers were over 28 yd from the leader; the leader's group
 * waits added up to 126 s, spent standing on the patrol routes, and a pack that met the leader at +5:28 found the
 * tank's group strung out along 100 yd of corridor (the tank's first hit came 3.9 s after the pack's). The decision is
 * pure (free of game types, tests/ builds it): the caller reads the distances.
 */

#ifndef _PLAYERBOT_LOOTLEASHPOLICY_H
#define _PLAYERBOT_LOOTLEASHPOLICY_H

#include "FollowGapPolicy.h"

namespace LootLeashPolicy
{
// A bot further from the leader than this is a straggler (the same distance the [FOLLOW] gap line and the proof run's
// group waits use): it follows instead of walking to a corpse.
constexpr float LEADER_LEASH_YARDS = FollowGapPolicy::FAR_YARDS;
// A loot target is picked within AiPlayerbot.LootDistance (15 yd) of the bot; a target further than this is stale (the
// bot walked on with the leader) and is dropped. The slack covers a walk that bends around a wall.
constexpr float WALK_MAX_YARDS = 25.0f;
// A corpse this near needs no walk: the bot takes it from where it stands whatever the leader does.
constexpr float HAND_REACH_YARDS = 6.0f;

// ledByPlayer: out of combat in a five-player dungeon behind a player leader. Everywhere else (questing alone,
// groups of bots, raids, battlegrounds) the rule does not apply and the old behaviour stays.
constexpr bool MayWalkToLoot(bool ledByPlayer, float lootFromBot, float botFromLeader)
{
    if (!ledByPlayer || lootFromBot <= HAND_REACH_YARDS)
        return true;
    return lootFromBot <= WALK_MAX_YARDS && botFromLeader <= LEADER_LEASH_YARDS;
}
}

#endif
