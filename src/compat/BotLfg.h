/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_COMPAT_BOTLFG_H
#define AWARE_BOTS_COMPAT_BOTLFG_H

#include "LFGMgr.h"
#include "LockedAccess.h"
#include "Player.h"

#include <mutex>

// The core's LFG manager keeps its player and group data in std::maps that its getters read with operator[], which
// inserts an entry for a guid it has not seen. It has no lock because the core calls it from the world thread. Bot AI asks
// it on every map update thread (AllowActivity alone asks twice per bot and tick), so two bots whose first question came
// together on two threads could both insert into one map. Every module call goes through BotLfg(), which holds one mutex
// for the call, and the two Player helpers below do the same for the core methods that ask the manager. A call that
// returns a reference into the manager's maps (GetSelectedDungeons) hands it out after the lock is gone: only the world
// thread may keep such a reference, because no map thread runs while it works.
inline std::recursive_mutex& BotLfgMutex()
{
    static std::recursive_mutex mutex;
    return mutex;
}

inline LockedAccess<lfg::LFGMgr> BotLfg() { return LockedAccess<lfg::LFGMgr>(sLFGMgr, BotLfgMutex()); }

// Player::isUsingLfg and Player::inRandomLfgDungeon, with the manager asked under the lock.
inline bool BotIsUsingLfg(Player* player)
{
    if (BotLfg()->GetState(player->GetGUID()) != lfg::LFG_STATE_NONE)
        return true;

    if (uint64 const groupGuid = BotLfg()->GetGroup(player->GetGUID()))
        return BotLfg()->GetState(groupGuid) != lfg::LFG_STATE_NONE;

    return false;
}

inline bool BotInRandomLfgDungeon(Player* player)
{
    if (!BotLfg()->selectedRandomLfgDungeon(player->GetGUID()))
        return false;

    Map const* map = player->GetMap();
    return BotLfg()->inLfgDungeonMap(player->GetGUID(), map->GetId(), map->GetDifficulty());
}

#endif
