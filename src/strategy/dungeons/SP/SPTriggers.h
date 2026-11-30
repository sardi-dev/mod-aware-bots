#pragma once
#include "Trigger.h"

class SpSpreadTrigger : public Trigger
{
public:
    SpSpreadTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sp spread") {}
    bool IsActive() override;
};

class SpFrontalTrigger : public Trigger
{
public:
    SpFrontalTrigger(PlayerbotAI* botAI) : Trigger(botAI, "sp frontal") {}
    bool IsActive() override;
};

