#pragma once
#include "Strategy.h"

class TbcDungeonBloodFurnaceStrategy : public Strategy
{
public:
    TbcDungeonBloodFurnaceStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "tbc-blood-furnace"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};
