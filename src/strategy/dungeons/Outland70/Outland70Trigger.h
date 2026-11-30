#pragma once
#include "Trigger.h"
class Outland70Trigger : public Trigger
{
public:
    Outland70Trigger(PlayerbotAI* ai, std::string const& name) : Trigger(ai, name) {}
    bool IsActive() override;
};
