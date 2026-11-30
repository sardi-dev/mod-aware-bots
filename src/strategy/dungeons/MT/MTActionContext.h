#pragma once
#include "AiObjectContext.h"
#include "MTActions.h"

class TbcDungeonManaTombsActionContext : public NamedObjectContext<Action>
{
public:
    TbcDungeonManaTombsActionContext()
    {
        creators["mt frost"] = &TbcDungeonManaTombsActionContext::frost;
        creators["mt shell"] = &TbcDungeonManaTombsActionContext::shell;
        creators["mt beacon"] = &TbcDungeonManaTombsActionContext::beacon;
    }
private:
    static Action* frost(PlayerbotAI* botAI) { return new MtFrostAction(botAI); }
    static Action* shell(PlayerbotAI* botAI) { return new MtShellAction(botAI); }
    static Action* beacon(PlayerbotAI* botAI) { return new MtBeaconAction(botAI); }
};
