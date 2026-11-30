#pragma once
#include "AiObjectContext.h"
#include "MTTriggers.h"

class TbcDungeonManaTombsTriggerContext : public NamedObjectContext<Trigger>
{
public:
    TbcDungeonManaTombsTriggerContext()
    {
        creators["mt frost"] = &TbcDungeonManaTombsTriggerContext::frost;
        creators["mt shell"] = &TbcDungeonManaTombsTriggerContext::shell;
        creators["mt beacon"] = &TbcDungeonManaTombsTriggerContext::beacon;
    }
private:
    static Trigger* frost(PlayerbotAI* botAI) { return new MtFrostTrigger(botAI); }
    static Trigger* shell(PlayerbotAI* botAI) { return new MtShellTrigger(botAI); }
    static Trigger* beacon(PlayerbotAI* botAI) { return new MtBeaconTrigger(botAI); }
};
