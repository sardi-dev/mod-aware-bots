#include "ACotStrategy.h"
#include "ACotMultipliers.h"

void TbcShadowLabyrinthStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("sl sonic", NextAction::array(0, new NextAction("sl sonic", ACTION_EMERGENCY + 4), nullptr)));
    triggers.push_back(new TriggerNode("sl traveler", NextAction::array(0, new NextAction("sl traveler", ACTION_RAID + 2), nullptr)));
    triggers.push_back(new TriggerNode("sl rain", NextAction::array(0, new NextAction("sl rain", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("acot stop", NextAction::array(0, new NextAction("acot stop", ACTION_EMERGENCY + 3), nullptr)));
}
void TbcOldHillsbradStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("oh whirlwind", NextAction::array(0, new NextAction("oh whirlwind", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("oh breath", NextAction::array(0, new NextAction("oh breath", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("oh interrupt", NextAction::array(0, new NextAction("oh interrupt", ACTION_EMERGENCY + 1), nullptr)));
    triggers.push_back(new TriggerNode("oh assist", NextAction::array(0, new NextAction("oh assist", ACTION_RAID + 1), nullptr)));
    triggers.push_back(new TriggerNode("acot stop", NextAction::array(0, new NextAction("acot stop", ACTION_EMERGENCY + 3), nullptr)));
}
void TbcShadowLabyrinthStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new ACotProtectionMultiplier(botAI));
}
void TbcOldHillsbradStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new ACotProtectionMultiplier(botAI));
}
