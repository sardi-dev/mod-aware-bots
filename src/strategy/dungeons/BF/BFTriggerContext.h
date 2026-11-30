#pragma once
#include "AiObjectContext.h"
#include "BFTriggers.h"

class TbcDungeonBloodFurnaceTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonBloodFurnaceTriggerContext()
    {
        creators["bf domination"] = &TbcDungeonBloodFurnaceTriggerContext::domination;
        creators["bf spread"] = &TbcDungeonBloodFurnaceTriggerContext::spread;
        creators["bf nova"] = &TbcDungeonBloodFurnaceTriggerContext::nova;
    }
private:
    static Trigger* spread(PlayerbotAI* botAI) { return new BfSpreadTrigger(botAI); }
    static Trigger* domination(PlayerbotAI* botAI) { return new BfDominationTrigger(botAI); }
    static Trigger* nova(PlayerbotAI* botAI) { return new BfNovaTrigger(botAI); }
};
