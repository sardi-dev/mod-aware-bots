#pragma once
#include "Strategy.h"

class TbcDungeonManaTombsStrategy : public Strategy
{
public:
    TbcDungeonManaTombsStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}
    std::string const getName() override { return "tbc-mana-tombs"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};
