/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GROUP_CALLS_H
#define AWARE_BOTS_GROUP_CALLS_H

#include "GroupCallPolicy.h"

#include <functional>

class Player;

// The one way bot AI changes a group (joins, leaves, disbands, builds a party, answers an invite, hands over the lead). The
// core's Group has no lock and bot AI runs on the map update threads, so with more than one map thread the change is queued
// on PlayerbotWorldThreadProcessor and made on the world thread, in the same world tick (the queue is run after the maps
// finished, PlayerbotsWorldScript::OnUpdate). The queued call carries the bot's guid and a closure of guids and plain values;
// it finds the player again, drops itself with a [GROUPQ] line when the situation changed (GroupCallPolicy.h), and then runs
// the work, which re-finds every other player and the group itself. With one map thread, or when the caller already is on
// the world thread (a manager tick, a GM command), the work runs at once, exactly as before.
namespace GroupCalls
{
using Work = std::function<void(Player*)>;

enum class Outcome
{
    RanNow,   // the work ran in this call
    Queued,   // the work waits for the world thread
    Pending,  // the same call of this bot already waits; nothing was added
    Lost      // the world thread queue is full; nothing will run
};

/// True when a call from here must wait for the world thread.
bool MustQueue();

/// Whether the same call of this bot already waits in the queue (for an invite: to the player with this low guid).
bool IsPending(Player* bot, GroupCallPolicy::Kind kind, uint32 otherLow = 0);

/// Runs `work(bot)` now, or queues it. `expectedGroup` is the guid of the group the bot was in when the call was asked for
/// (Group::GetGUID, 0 for none); `name` is for the log; `otherLow` tells two calls of the same kind apart (the invited
/// player). The closure must not hold a Player, Group or PlayerbotAI pointer.
Outcome Submit(Player* bot, GroupCallPolicy::Kind kind, char const* name, uint64 expectedGroup, Work work,
    uint32 otherLow = 0);
}  // namespace GroupCalls

#endif
