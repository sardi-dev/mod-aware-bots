#pragma once
#include "Multiplier.h"
class ACotProtectionMultiplier : public Multiplier
{
public:
    ACotProtectionMultiplier(PlayerbotAI* ai) : Multiplier(ai, "acot protection") {}
    float GetValue(Action* action) override;
};
