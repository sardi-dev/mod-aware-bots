/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESMULTIPLIERS_H
#define PLAYERBOTS_TOESMULTIPLIERS_H

#include "Multiplier.h"

// Terrace of Endless Spring, normal 10 and 25 players. A multiplier stops only the actions aimed at the protected
// target (or the kind of movement the rule forbids); heals, cleanses, interrupts and every action on other targets
// pass. The sources of each rule are in docs/raids/terrace-of-endless-spring.md.

// A damage dealer with a target named by a rule keeps it: the stock "assist the tank" choice stops while there is one.
class ToESFocusMultiplier : public Multiplier
{
public:
    ToESFocusMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes focus") {}
    float GetValue(Action* action) override;
};

// Once a protector is near death, no area attack that would reach more than one protector: the death of the first
// heals the others in full.
class ToESProtectorAoeMultiplier : public Multiplier
{
public:
    ToESProtectorAoeMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes protector aoe") {}
    float GetValue(Action* action) override;
};

// The stock party dispel waits for the heals: it does not cleanse a Lightning Prison while a member needs one.
class ToESPrisonDispelOrderMultiplier : public Multiplier
{
public:
    ToESPrisonDispelOrderMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes prison dispel order") {}
    float GetValue(Action* action) override;
};

// By day Tsulong is healed: nothing harmful is aimed at him.
class ToESDayHarmMultiplier : public Multiplier
{
public:
    ToESDayHarmMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes day harm") {}
    float GetValue(Action* action) override;
};

// Hidden Lei Shi cannot be targeted: only an area attack from a member within sight of the clues may aim at her.
class ToESHiddenLeiShiMultiplier : public Multiplier
{
public:
    ToESHiddenLeiShiMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes hidden lei shi") {}
    float GetValue(Action* action) override;
};

// During Get Away! nobody moves away from Lei Shi: the retreat and spread movements of the stock strategies stop.
class ToESGetAwayMultiplier : public Multiplier
{
public:
    ToESGetAwayMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "toes get away") {}
    float GetValue(Action* action) override;
};

#endif
