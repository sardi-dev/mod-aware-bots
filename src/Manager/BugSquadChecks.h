/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef MOD_AWARE_BOTS_BUGSQUADCHECKS_H
#define MOD_AWARE_BOTS_BUGSQUADCHECKS_H

#include "Define.h"
#include <string>

class Player;
class PlayerbotAI;
class WorldPosition;
class WorldObject;

namespace BugSquadChecks
{
    // Call only after BugSquad::Enabled().
    void OnMissingEnder(Player* bot, uint32 questId, uint32 visits);
    void OnObjective(Player* bot, char const* type, uint32 id, char const* why, uint32 tries, std::string const& diagnostics, bool stuck = false);
    void OnDrop(Player* bot, uint32 item, char const* why, uint32 tries, uint32 held, uint32 needed, std::string const& diagnostics);
    void OnGiver(Player* bot, uint32 entry, WorldObject* object, char const* why, float distance);
    bool BeforeAbandon(Player* bot, PlayerbotAI* ai, uint32 questId, char const* reason, WorldPosition const* goal = nullptr);
    void OnQuestFinished(Player* bot, uint32 questId);
    void OnLogout(Player* bot);
}

#endif
