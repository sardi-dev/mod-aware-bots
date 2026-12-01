/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESSTRATEGY_H
#define PLAYERBOTS_TOESSTRATEGY_H

#include "Strategy.h"

// Terrace of Endless Spring (map 996), normal 10 and 25 players, strategy "mop-toes". New for this module: no
// mod-playerbots strategy exists for it. The heroic difficulties are not covered (PlayerbotAI::ApplyInstanceStrategies
// adds the strategy on the two normal ones only). Sources: docs/raids/terrace-of-endless-spring.md.
class RaidToESStrategy : public Strategy
{
public:
    RaidToESStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "mop-toes"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};

#endif
