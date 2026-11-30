#pragma once
#include "Trigger.h"

class BfNovaTrigger : public Trigger
{
public:
    BfNovaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bf nova") {}
    bool IsActive() override;
};

class BfDominationTrigger : public Trigger
{
public:
    BfDominationTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bf domination") {}
    bool IsActive() override;
};
class BfSpreadTrigger : public Trigger
{
public:
    BfSpreadTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bf spread") {}
    bool IsActive() override;
};

class BfCloudTrigger : public Trigger
{
public:
    BfCloudTrigger(PlayerbotAI* botAI) : Trigger(botAI, "bf cloud") {}
    bool IsActive() override;
};
