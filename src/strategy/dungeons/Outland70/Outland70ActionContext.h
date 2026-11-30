#pragma once
#include "AiObjectContext.h"
#include "Outland70Actions.h"
class Outland70ActionContext : public NamedObjectContext<Action>
{
public:
    Outland70ActionContext()
    {
        creators["o70 shattered"] = &shattered;
        creators["o70 steam"] = &steam;
        creators["o70 botanica"] = &botanica;
        creators["o70 arcatraz"] = &arcatraz;
        creators["o70 escort"] = &escort;
        creators["o70 dance"] = &dance;
        creators["o70 whirlwind"] = &whirlwind;
        creators["o70 stop"] = &stop;
        creators["o70 interrupt"] = &interrupt;
    }
private:
    static Action* shattered(PlayerbotAI* ai) { return new Outland70Attack(ai, "o70 shattered"); }
    static Action* steam(PlayerbotAI* ai) { return new Outland70Attack(ai, "o70 steam"); }
    static Action* botanica(PlayerbotAI* ai) { return new Outland70Attack(ai, "o70 botanica"); }
    static Action* arcatraz(PlayerbotAI* ai) { return new Outland70Attack(ai, "o70 arcatraz"); }
    static Action* escort(PlayerbotAI* ai) { return new Outland70Attack(ai, "o70 escort"); }
    static Action* dance(PlayerbotAI* ai) { return new Outland70Move(ai, "o70 dance"); }
    static Action* whirlwind(PlayerbotAI* ai) { return new Outland70Move(ai, "o70 whirlwind"); }
    static Action* stop(PlayerbotAI* ai) { return new Outland70Stop(ai); }
    static Action* interrupt(PlayerbotAI* ai) { return new Outland70Interrupt(ai); }
};
