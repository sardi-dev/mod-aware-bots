#pragma once
#include "Multiplier.h"
class Outland70Multiplier : public Multiplier
{
public:
    Outland70Multiplier(PlayerbotAI* ai) : Multiplier(ai, "o70 protection") {}
    float GetValue(Action* action) override;
};
