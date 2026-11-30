#pragma once
#include "Multiplier.h"
class MtShellMultiplier : public Multiplier
{
public:
    MtShellMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "mt shell") {}
    float GetValue(Action* action) override;
};
