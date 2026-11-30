#pragma once
#include "AiObjectContext.h"
#include "Outland70Trigger.h"
class Outland70TriggerContext : public NamedObjectContext<Trigger>
{
public:
    Outland70TriggerContext()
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
    static Trigger* shattered(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 shattered"); }
    static Trigger* steam(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 steam"); }
    static Trigger* botanica(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 botanica"); }
    static Trigger* arcatraz(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 arcatraz"); }
    static Trigger* escort(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 escort"); }
    static Trigger* dance(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 dance"); }
    static Trigger* whirlwind(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 whirlwind"); }
    static Trigger* stop(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 stop"); }
    static Trigger* interrupt(PlayerbotAI* ai) { return new Outland70Trigger(ai, "o70 interrupt"); }
};
