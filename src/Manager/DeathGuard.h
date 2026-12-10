/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Owner decision 2026-12-09 (Utils/DeathGuardPolicy.h): the recent deaths of each random bot (time, zone, the quest it
 * was on), so a bot that keeps dying in one place drops that work. Kept in memory only: a restart forgets them, which
 * is fine for a 15 minute window.
 */

#ifndef MOD_AWARE_BOTS_DEATHGUARD_H
#define MOD_AWARE_BOTS_DEATHGUARD_H

#include "DeathGuardPolicy.h"
#include "Define.h"

class Player;

namespace DeathGuard
{
    // AiPlayerbot.DeathGuard.SicknessErrands on, a random bot, and Resurrection Sickness on it.
    bool Sick(Player* bot);

    // One death of a random bot (the creature kill hook); `questId` is the quest it was working on, or 0.
    void NoteDeath(Player* bot, uint32 questId);

    // True once when the bot died LoopDeaths times within LoopMinutes in one zone; `out` names the last such death.
    // The history is cleared so the same deaths do not fire again.
    bool TakeLoop(Player* bot, DeathGuardPolicy::Death& out);

    // The zone the bot avoids after a death loop, until AvoidMinutes have passed (0 = none).
    void Avoid(Player* bot, uint32 zoneId);
    bool Avoided(Player* bot, uint32 zoneId);
}

#endif
