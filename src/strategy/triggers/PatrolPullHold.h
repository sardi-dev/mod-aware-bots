/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * The tank holds a ready pull while a patrolling creature is, or soon will be, within its aggro radius plus a margin of
 * the pull (PatrolPullPolicy.h). One instance lives in the mark pull trigger; the state is the last reading of each
 * creature, read at most once a second from the cached "possible targets no los" value, not a scan of its own.
 */

#ifndef MOD_AWARE_BOTS_PATROLPULLHOLD_H
#define MOD_AWARE_BOTS_PATROLPULLHOLD_H

#include "Common.h"

#include <ctime>
#include <string>
#include <unordered_map>

class Creature;
class Player;
class PlayerbotAI;
class Unit;

// On a waypoint path or moving, or a member of a formation whose leader walks (the members of a patrolling pack have no
// path of their own). Shared with the crowd control pick, which leaves such creatures alone (BT-798).
bool PatrolWalks(Creature* creature);

class PatrolPullHold
{
public:
    // True while `tank` should not pull `target` yet. Logs one [PULL] line when a hold starts and one when it ends.
    bool Holds(PlayerbotAI* botAI, Unit* target);
    // The pull is no longer pending (fight started, mark gone): ends a running hold with a log line, else does nothing.
    void Release(Player* tank, char const* reason);

private:
    struct Seen
    {
        float distance;
        uint32 atMs;
    };

    void Scan(PlayerbotAI* botAI, Unit* target, uint32 nowMs);

    std::unordered_map<uint64, Seen> seen;
    uint64 markGuid = 0;
    // The mark the last scan line was written for.
    uint64 scanLoggedGuid = 0;
    uint32 markEntry = 0;
    uint32 lastScanMs = 0;
    bool scanned = false;
    bool threat = false;
    bool holding = false;
    // The cap passed for this mark: it is pulled without another hold.
    bool capSpent = false;
    time_t holdSince = 0;
    time_t firstHoldAt = 0;
    // The creature that holds the pull, for the log.
    std::string patrolName;
    uint32 patrolEntry = 0;
    bool patrolBoss = false;
    float patrolDistance = 0.0f;
    float patrolClosing = 0.0f;
    float patrolAggro = 0.0f;
};

#endif
