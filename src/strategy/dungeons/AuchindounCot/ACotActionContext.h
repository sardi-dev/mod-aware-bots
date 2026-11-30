#pragma once
#include "AiObjectContext.h"
#include "ACotActions.h"
class ACotActionContext : public NamedObjectContext<Action>
{
public:
    ACotActionContext()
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
    static Action* sonic(PlayerbotAI* ai) { return new ACotMoveAction(ai, "sl sonic"); }
    static Action* traveler(PlayerbotAI* ai) { return new ACotAttackAction(ai, "sl traveler"); }
    static Action* assist(PlayerbotAI* ai) { return new ACotAttackAction(ai, "oh assist"); }
    static Action* rain(PlayerbotAI* ai) { return new ACotMoveAction(ai, "sl rain"); }
    static Action* whirlwind(PlayerbotAI* ai) { return new ACotMoveAction(ai, "oh whirlwind"); }
    static Action* breath(PlayerbotAI* ai) { return new ACotMoveAction(ai, "oh breath"); }
    static Action* interrupt(PlayerbotAI* ai) { return new ACotInterruptAction(ai); }
    static Action* stop(PlayerbotAI* ai) { return new ACotStopAction(ai); }
};
