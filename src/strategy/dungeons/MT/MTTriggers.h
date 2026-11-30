#pragma once
#include "Trigger.h"

class MtShellTrigger : public Trigger
{
public:
    MtShellTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mt shell") {}
    bool IsActive() override;
};

class MtBeaconTrigger : public Trigger
{
public:
    MtBeaconTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mt beacon") {}
    bool IsActive() override;
};

class MtFrostTrigger : public Trigger
{
public:
    MtFrostTrigger(PlayerbotAI* botAI) : Trigger(botAI, "mt frost") {}
    bool IsActive() override;
};
