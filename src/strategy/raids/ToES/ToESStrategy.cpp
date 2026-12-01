/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "ToESStrategy.h"

#include "Playerbots.h"
#include "ToESMultipliers.h"

namespace
{
// One node: a trigger and the action of the same name at a priority. Movement out of a danger sits above the target
// choices, which sit above the stock heals (a damage dealer's target is no heal's business).
void Add(std::vector<TriggerNode*>& triggers, char const* name, float priority)
{
    triggers.push_back(new TriggerNode(name, NextAction::array(0, new NextAction(name, priority), nullptr)));
}
}  // namespace

void RaidToESStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    // Protectors of the Endless
    Add(triggers, "toes defiled ground", ACTION_EMERGENCY + 1);
    Add(triggers, "toes cleansing waters", ACTION_RAID + 6);
    Add(triggers, "toes lightning prison", ACTION_DISPEL + 1);
    Add(triggers, "toes waters stand", ACTION_RAID + 4);
    Add(triggers, "toes corrupted waters", ACTION_RAID + 3);
    Add(triggers, "toes protector order", ACTION_RAID + 2);

    // Tsulong
    Add(triggers, "toes sunbeam enter", ACTION_RAID + 6);
    Add(triggers, "toes sunbeam leave", ACTION_RAID + 5);
    Add(triggers, "toes unstable sha", ACTION_RAID + 3);
    Add(triggers, "toes terror tank", ACTION_RAID + 3);
    Add(triggers, "toes terror kill", ACTION_RAID + 2);
    Add(triggers, "toes day stand", ACTION_RAID + 4);
    Add(triggers, "toes day heal", ACTION_RAID + 3);

    // Lei Shi
    Add(triggers, "toes get away", ACTION_RAID + 8);
    Add(triggers, "toes hide spread", ACTION_RAID + 4);
    Add(triggers, "toes hide area", ACTION_RAID + 5);
    Add(triggers, "toes protect tank", ACTION_RAID + 4);
    Add(triggers, "toes protect dps", ACTION_RAID + 3);

    // Sha of Fear
    Add(triggers, "toes breath wall", ACTION_EMERGENCY + 2);
    Add(triggers, "toes thrash", ACTION_EMERGENCY + 3);
    Add(triggers, "toes light keeper", ACTION_RAID + 3);
    Add(triggers, "toes shrine bowman", ACTION_RAID + 4);
    Add(triggers, "toes shrine return", ACTION_RAID + 5);
}

void RaidToESStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new ToESFocusMultiplier(botAI));
    multipliers.push_back(new ToESProtectorAoeMultiplier(botAI));
    multipliers.push_back(new ToESPrisonDispelOrderMultiplier(botAI));
    multipliers.push_back(new ToESDayHarmMultiplier(botAI));
    multipliers.push_back(new ToESHiddenLeiShiMultiplier(botAI));
    multipliers.push_back(new ToESGetAwayMultiplier(botAI));
}
