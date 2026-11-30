#include "MTStrategy.h"
#include "MTMultipliers.h"

void TbcDungeonManaTombsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("mt frost", NextAction::array(0, new NextAction("mt frost", ACTION_EMERGENCY + 3), nullptr)));
    triggers.push_back(new TriggerNode("mt shell", NextAction::array(0, new NextAction("mt shell", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("mt beacon", NextAction::array(0, new NextAction("mt beacon", ACTION_EMERGENCY + 2), nullptr)));
}

void TbcDungeonManaTombsStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new MtShellMultiplier(botAI));
}
