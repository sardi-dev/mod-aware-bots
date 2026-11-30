#pragma once
#include "AiObjectContext.h"
#include "ACotTriggers.h"
class ACotTriggerContext : public NamedObjectContext<Trigger>
{
public:
    ACotTriggerContext()
    {
        creators["sl sonic"] = &sonic;
        creators["sl traveler"] = &traveler;
        creators["sl rain"] = &rain;
        creators["oh whirlwind"] = &whirlwind;
        creators["oh breath"] = &breath;
        creators["oh assist"] = &assist;
        creators["oh interrupt"] = &interrupt;
        creators["acot stop"] = &stop;
    }
private:
    static Trigger* sonic(PlayerbotAI* ai) { return new ACotTrigger(ai, "sl sonic"); }
    static Trigger* traveler(PlayerbotAI* ai) { return new ACotTrigger(ai, "sl traveler"); }
    static Trigger* rain(PlayerbotAI* ai) { return new ACotTrigger(ai, "sl rain"); }
    static Trigger* whirlwind(PlayerbotAI* ai) { return new ACotTrigger(ai, "oh whirlwind"); }
    static Trigger* breath(PlayerbotAI* ai) { return new ACotTrigger(ai, "oh breath"); }
    static Trigger* assist(PlayerbotAI* ai) { return new ACotTrigger(ai, "oh assist"); }
    static Trigger* interrupt(PlayerbotAI* ai) { return new ACotTrigger(ai, "oh interrupt"); }
    static Trigger* stop(PlayerbotAI* ai) { return new ACotTrigger(ai, "acot stop"); }
};
