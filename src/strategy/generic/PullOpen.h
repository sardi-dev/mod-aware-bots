/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef _PLAYERBOT_PULLOPEN_H
#define _PLAYERBOT_PULLOPEN_H

class Player;
class PlayerbotAI;
class Unit;

// Reads the game state for PullOpenPolicy (the decisions are in the policy, tested in tests/).
namespace PullOpen
{
// The bot's opening action on `target` (a damage spell, a pet attack, a healer's damage spell) waits for the tank's
// first hits: a five-player dungeon group with a living tank that has no threat on the target yet.
bool WaitsForTank(Player* bot, Unit* target);
// An area action centred on `target` or on the bot would reach a creature nobody has pulled.
bool AreaWakesBystanders(PlayerbotAI* botAI, Unit* target);
}  // namespace PullOpen

#endif
