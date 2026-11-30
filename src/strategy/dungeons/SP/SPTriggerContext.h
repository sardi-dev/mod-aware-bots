#pragma once
#include "AiObjectContext.h"
#include "SPTriggers.h"

class TbcDungeonSlavePensTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonSlavePensTriggerContext()
    {
        creators["sp totem"] = &TbcDungeonSlavePensTriggerContext::totem;
        creators["sp spread"] = &TbcDungeonSlavePensTriggerContext::spread;
        creators["sp frontal"] = &TbcDungeonSlavePensTriggerContext::frontal;
    }
private:
    static Trigger* totem(PlayerbotAI* botAI) { return new SpTotemTrigger(botAI); }
    static Trigger* spread(PlayerbotAI* botAI) { return new SpSpreadTrigger(botAI); }
    static Trigger* frontal(PlayerbotAI* botAI) { return new SpFrontalTrigger(botAI); }
};
