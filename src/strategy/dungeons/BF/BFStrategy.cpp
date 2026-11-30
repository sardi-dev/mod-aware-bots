#include "BFStrategy.h"
#include "BFMultipliers.h"

void TbcDungeonBloodFurnaceStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("bf domination", NextAction::array(0, new NextAction("bf domination", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("bf cloud", NextAction::array(0, new NextAction("bf cloud", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("bf spread", NextAction::array(0, new NextAction("bf spread", ACTION_RAID + 1), nullptr)));
    triggers.push_back(new TriggerNode("bf nova", NextAction::array(0, new NextAction("bf nova", ACTION_EMERGENCY + 2), nullptr)));
}

void TbcDungeonBloodFurnaceStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new BfDominationMultiplier(botAI));
    multipliers.push_back(new BfNovaMultiplier(botAI));
}
