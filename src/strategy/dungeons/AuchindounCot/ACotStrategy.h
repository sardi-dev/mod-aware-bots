#pragma once
#include "Strategy.h"

class TbcShadowLabyrinthStrategy : public Strategy
{
public:
    TbcShadowLabyrinthStrategy(PlayerbotAI* ai) : Strategy(ai) {}
    std::string const getName() override { return "tbc-shadow-labyrinth"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};
class TbcOldHillsbradStrategy : public Strategy
{
public:
    TbcOldHillsbradStrategy(PlayerbotAI* ai) : Strategy(ai) {}
    std::string const getName() override { return "tbc-old-hillsbrad"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;
};
