#pragma once
#include "Strategy.h"

class TbcDungeonSlavePensStrategy : public Strategy
{
public:
    TbcDungeonSlavePensStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "tbc-slave-pens"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};
