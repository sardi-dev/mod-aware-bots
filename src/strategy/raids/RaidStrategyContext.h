/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

// AC Ai/Raid/RaidStrategyContext.h:1-77. Only the raids already ported to this fork are registered; each raid port
// adds its include + creator + factory line here, in AC's order. The map id to strategy name switch is
// PlayerbotAI::ApplyInstanceStrategies (AI/PlayerbotAI.cpp), which already names every AC raid. "sunwell" is this
// module's own (AC has no Sunwell Plateau strategy).

#ifndef PLAYERBOTS_RAIDSTRATEGYCONTEXT_H
#define PLAYERBOTS_RAIDSTRATEGYCONTEXT_H

#include "Aq20Strategy.h"
#include "EoEStrategy.h"
#include "BTStrategy.h"
#include "BWLStrategy.h"
#include "GruulStrategy.h"
#include "HyjalStrategy.h"
#include "ICCStrategy.h"
#include "NaxxStrategy.h"
#include "OSStrategy.h"
#include "KaraStrategy.h"
#include "MCStrategy.h"
#include "MagStrategy.h"
#include "OnyStrategy.h"
#include "RSStrategy.h"
#include "SSCStrategy.h"
#include "Strategy.h"
#include "ToCStrategy.h"
#include "ToESStrategy.h"
#include "UldStrategy.h"
#include "VoAStrategy.h"
#include "SunwellStrategy.h"
#include "TKStrategy.h"

class RaidStrategyContext : public NamedObjectContext<Strategy>
{
public:
    RaidStrategyContext() : NamedObjectContext<Strategy>(false, true)
    {
        creators["aq20"] = &RaidStrategyContext::aq20;
        creators["moltencore"] = &RaidStrategyContext::moltencore;
        creators["bwl"] = &RaidStrategyContext::bwl;
        creators["karazhan"] = &RaidStrategyContext::karazhan;
        creators["gruulslair"] = &RaidStrategyContext::gruulslair;
        creators["magtheridon"] = &RaidStrategyContext::magtheridon;
        creators["ssc"] = &RaidStrategyContext::ssc;
        creators["tempestkeep"] = &RaidStrategyContext::tempestkeep;
        creators["hyjal"] = &RaidStrategyContext::hyjal;
        creators["naxx"] = &RaidStrategyContext::naxx;
        creators["wotlk-os"] = &RaidStrategyContext::wotlk_os;
        creators["wotlk-eoe"] = &RaidStrategyContext::wotlk_eoe;
        creators["voa"] = &RaidStrategyContext::voa;
        creators["ulduar"] = &RaidStrategyContext::ulduar;
        creators["totc"] = &RaidStrategyContext::totc;
        creators["mop-toes"] = &RaidStrategyContext::mop_toes;
        creators["icc"] = &RaidStrategyContext::icc;
        creators["rs"] = &RaidStrategyContext::rs;
        creators["blacktemple"] = &RaidStrategyContext::blacktemple;
        creators["onyxia"] = &RaidStrategyContext::onyxia;
        creators["sunwell"] = &RaidStrategyContext::sunwell;
    }

private:
    static Strategy* aq20(PlayerbotAI* botAI) { return new RaidAq20Strategy(botAI); }
    static Strategy* moltencore(PlayerbotAI* botAI) { return new RaidMcStrategy(botAI); }
    static Strategy* bwl(PlayerbotAI* botAI) { return new RaidBwlStrategy(botAI); }
    static Strategy* karazhan(PlayerbotAI* botAI) { return new RaidKarazhanStrategy(botAI); }
    static Strategy* gruulslair(PlayerbotAI* botAI) { return new RaidGruulsLairStrategy(botAI); }
    static Strategy* magtheridon(PlayerbotAI* botAI) { return new RaidMagtheridonStrategy(botAI); }
    static Strategy* ssc(PlayerbotAI* botAI) { return new RaidSscStrategy(botAI); }
    static Strategy* tempestkeep(PlayerbotAI* botAI) { return new RaidTempestKeepStrategy(botAI); }
    static Strategy* hyjal(PlayerbotAI* botAI) { return new RaidHyjalStrategy(botAI); }
    static Strategy* naxx(PlayerbotAI* botAI) { return new RaidNaxxStrategy(botAI); }
    static Strategy* wotlk_os(PlayerbotAI* botAI) { return new RaidOsStrategy(botAI); }
    static Strategy* wotlk_eoe(PlayerbotAI* botAI) { return new RaidEoEStrategy(botAI); }
    static Strategy* voa(PlayerbotAI* botAI) { return new RaidVoAStrategy(botAI); }
    static Strategy* ulduar(PlayerbotAI* botAI) { return new RaidUlduarStrategy(botAI); }
    static Strategy* totc(PlayerbotAI* botAI) { return new RaidToCStrategy(botAI); }
    static Strategy* mop_toes(PlayerbotAI* botAI) { return new RaidToESStrategy(botAI); }
    static Strategy* icc(PlayerbotAI* botAI) { return new RaidIccStrategy(botAI); }
    static Strategy* rs(PlayerbotAI* botAI) { return new RaidRsStrategy(botAI); }
    static Strategy* blacktemple(PlayerbotAI* botAI) { return new RaidBlackTempleStrategy(botAI); }
    static Strategy* onyxia(PlayerbotAI* botAI) { return new RaidOnyxiaStrategy(botAI); }
    static Strategy* sunwell(PlayerbotAI* botAI) { return new RaidSunwellStrategy(botAI); }
};

#endif
