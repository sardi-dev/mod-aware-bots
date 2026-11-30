#include "SPStrategy.h"
#include "SPMultipliers.h"

void TbcDungeonSlavePensStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("sp totem", NextAction::array(0, new NextAction("sp totem", ACTION_RAID + 2), nullptr)));
    triggers.push_back(new TriggerNode("sp spread", NextAction::array(0, new NextAction("sp spread", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("sp frontal", NextAction::array(0, new NextAction("sp frontal", ACTION_EMERGENCY + 2), nullptr)));
}

void TbcDungeonSlavePensStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    (void)multipliers;
}
