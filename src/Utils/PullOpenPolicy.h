/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Role sheet dps.md gap 14: the opening of a pull. A damage dealer, a healer's damage spell and a hunter pet do not
 * open on a mob the tank has not touched yet, and an area spell does not wake a pack nobody pulled. Free of game types
 * for tests/.
 */

#ifndef _PLAYERBOT_PULLOPENPOLICY_H
#define _PLAYERBOT_PULLOPENPOLICY_H

#include <cstdint>
#include <string>

namespace PullOpenPolicy
{
// Slave Pens and Underbog proof runs, 2026-11-30: the tank started its attack in the same second as the mark, which
// counts as engaged for every other bot, but its first hit (and so its threat) came 2 to 9 seconds later; Hunter's Mark,
// Holy Shock, Nether Tempest and the hunter pet had opened 1 to 8 seconds before it in every marked pull. The wait ends
// after this long for a tank that cannot reach the mob (the others must not stand idle for it).
constexpr std::uint32_t TANK_OPEN_WAIT_MS = 5000;
// A target the bot has not asked about for this long is a new fight: the clock starts again.
constexpr std::uint32_t FORGET_MS = 30000;
// Reach of the largest area spell a group member casts (Frost Nova 12 yd; Blizzard, Flamestrike and Rain of Fire 8 yd).
constexpr float AOE_BYSTANDER_YARDS = 12.0f;

// The wait applies to this reading at all: a bot that is not the tank, a living tank in the group that has no threat on
// the target yet, and nobody of the group being hit by the target (`victimIsGroupPlayer`, the bot included: that is a
// defence, never a wait).
constexpr bool WaitApplies(bool botIsTank, bool hasLiveTank, bool tankHasThreat, bool victimIsGroupPlayer)
{
    return !botIsTank && hasLiveTank && !tankHasThreat && !victimIsGroupPlayer;
}

// True when the bot's opening action must wait: the wait applies and the target has been in sight for less than the limit.
constexpr bool WaitsForTank(bool botIsTank, bool hasLiveTank, bool tankHasThreat, bool victimIsGroupPlayer,
                            std::uint32_t msSinceSeen)
{
    return WaitApplies(botIsTank, hasLiveTank, tankHasThreat, victimIsGroupPlayer) && msSinceSeen < TANK_OPEN_WAIT_MS;
}

// An area spell must not reach a creature that has not been pulled (it joins the fight and the tank loses the pack).
// The bot's own defence (the target hits the bot) and the tank (its area threat is its job) are exempt.
constexpr bool AreaWakesBystanders(bool botIsTank, bool victimIsBot, unsigned unpulledInReach)
{
    return !botIsTank && !victimIsBot && unpulledInReach > 0;
}

constexpr bool Forgotten(std::uint32_t msSinceLastAsked) { return msSinceLastAsked >= FORGET_MS; }

// The attacks that start by themselves and are not area spells: they carry no threat type, so the threat gate does not
// see them, but they open a fight like any spell.
inline bool IsAutoAttackSpell(std::string const& spell)
{
    return spell == "auto shot" || spell == "shoot" || spell == "shoot bow" || spell == "shoot gun" ||
        spell == "shoot crossbow" || spell == "throw";
}
}  // namespace PullOpenPolicy

#endif
