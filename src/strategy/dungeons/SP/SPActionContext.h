#pragma once
#include "AiObjectContext.h"
#include "SPActions.h"

class TbcDungeonSlavePensActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonSlavePensActionContext()
    {
        creators["sp totem"] = &TbcDungeonSlavePensActionContext::totem;
        creators["sp spread"] = &TbcDungeonSlavePensActionContext::spread;
        creators["sp frontal"] = &TbcDungeonSlavePensActionContext::frontal;
    }
private:
    static Action* totem(PlayerbotAI* botAI) { return new SpTotemAction(botAI); }
    static Action* spread(PlayerbotAI* botAI) { return new SpSpreadAction(botAI); }
    static Action* frontal(PlayerbotAI* botAI) { return new SpFrontalAction(botAI); }
};
