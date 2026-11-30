#pragma once
#include "AiObjectContext.h"
#include "BFActions.h"

class TbcDungeonBloodFurnaceActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonBloodFurnaceActionContext()
    {
        creators["bf domination"] = &TbcDungeonBloodFurnaceActionContext::domination;
        creators["bf cloud"] = &TbcDungeonBloodFurnaceActionContext::cloud;
        creators["bf spread"] = &TbcDungeonBloodFurnaceActionContext::spread;
        creators["bf nova"] = &TbcDungeonBloodFurnaceActionContext::nova;
    }
private:
    static Action* cloud(PlayerbotAI* botAI) { return new BfCloudAction(botAI); }
    static Action* spread(PlayerbotAI* botAI) { return new BfSpreadAction(botAI); }
    static Action* domination(PlayerbotAI* botAI) { return new BfDominationAction(botAI); }
    static Action* nova(PlayerbotAI* botAI) { return new BfNovaAction(botAI); }
};
