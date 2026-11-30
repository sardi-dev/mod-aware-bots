#pragma once
#include "Multiplier.h"
class BfDominationMultiplier : public Multiplier
{
public:
    BfDominationMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "bf domination") {}
    float GetValue(Action* action) override;
};
class BfNovaMultiplier : public Multiplier
{
public:
    BfNovaMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "bf nova") {}
    float GetValue(Action* action) override;
};
