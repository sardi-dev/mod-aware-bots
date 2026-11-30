#pragma once
#include "Trigger.h"
class ACotTrigger : public Trigger
{
public:
    ACotTrigger(PlayerbotAI* ai, std::string const& name) : Trigger(ai, name) {}
    bool IsActive() override;
};
