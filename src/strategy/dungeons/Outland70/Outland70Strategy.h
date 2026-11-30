#pragma once
#include "Strategy.h"

#define OUTLAND70_STRATEGY(ClassName, Name) \
class ClassName : public Strategy \
{ \
public: \
    ClassName(PlayerbotAI* ai) : Strategy(ai) {} \
    std::string const getName() override { return Name; } \
    void InitTriggers(std::vector<TriggerNode*>& triggers) override; \
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override; \
};
OUTLAND70_STRATEGY(TbcShatteredHallsStrategy, "tbc-shattered-halls")
OUTLAND70_STRATEGY(TbcSteamvaultStrategy, "tbc-steamvault")
OUTLAND70_STRATEGY(TbcBotanicaStrategy, "tbc-botanica")
OUTLAND70_STRATEGY(TbcArcatrazStrategy, "tbc-arcatraz")
OUTLAND70_STRATEGY(TbcBlackMorassStrategy, "tbc-black-morass")
#undef OUTLAND70_STRATEGY
