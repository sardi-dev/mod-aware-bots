/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef _PLAYERBOT_DUELPACEPOLICY_H
#define _PLAYERBOT_DUELPACEPOLICY_H

#include <cstdint>

// BT-760 (duel audit 2026-11-30): how fast a bot decides while it stands in a duel. A duel sets no combat flag until the
// first hit, and a bot out of combat decides once per 1 to 3 s (2 to 20 s in a rest area, PlayerbotAI::GetReactDelay).
// A caster that opens with a spell therefore stood still for the first 3 to 5 s of the duel while the melee side was
// already on it (audit duels of Phinette against Cosetta: first cast at +4 and +6 s, ticks 3 s apart). A player decides
// within the tier's reaction time of the countdown's end, so a bot with an accepted duel paces its ticks like a bot in
// combat, from the countdown on (the opener is ready when the flag drops).
namespace DuelPace
{
// inCombat: the bot carries the combat flag. combatEngine: its combat engine runs. duelAccepted: it has a duel whose
// countdown has started (DuelInfo::startTimer is set on the acceptance, startTime when the fight begins).
constexpr bool PacesLikeCombat(bool inCombat, bool combatEngine, bool duelAccepted)
{
    return inCombat || combatEngine || duelAccepted;
}

// A bot that requested the duel went to sleep for its out-of-combat tick before the other side answered (up to 3 s, 20 s in a
// rest area); when the countdown starts its wait is cut to this, so the requester is ready at the start like the one who accepted.
constexpr std::uint32_t DUEL_WAIT_CAP_MS = 600;

constexpr std::uint32_t CappedWait(std::uint32_t waitMs, bool duelAccepted)
{
    return duelAccepted && waitMs > DUEL_WAIT_CAP_MS ? DUEL_WAIT_CAP_MS : waitMs;
}

// The duel's own request, before the other side answered, does not count: nobody fights yet.
constexpr bool DuelAccepted(bool hasDuel, bool hasOpponent, std::int64_t startTimer)
{
    return hasDuel && hasOpponent && startTimer != 0;
}

// BT-761 (duel audit 2026-11-30): the rogue's "enemy out of melee" chain (stealth, sprint, reach melee) and the stealthed
// strategy's "sprint" edge fire in every duel at the first tick. Stealth was refused in combat 20 to 30 times per duel
// (AFFECTING_COMBAT, NOT_READY) and Sprint went off at once, in melee range, so that the chase after a Blink had no speed
// spell left. The 1v1 engine casts the speed spell by its own rule (SPEED: the gap stayed open past the reaction time).
constexpr bool StealthWorthTrying(bool inCombat) { return !inCombat; }
constexpr bool ClassSpeedAllowed(bool engineOwnsFight) { return !engineOwnsFight; }
}  // namespace DuelPace

#endif
