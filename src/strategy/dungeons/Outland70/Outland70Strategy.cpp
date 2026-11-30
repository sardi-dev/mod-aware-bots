#include "Outland70Strategy.h"
#include "Outland70Multiplier.h"

void TbcShatteredHallsStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("o70 shattered", NextAction::array(0, new NextAction("o70 shattered", ACTION_RAID + 2), nullptr)));
    triggers.push_back(new TriggerNode("o70 dance", NextAction::array(0, new NextAction("o70 dance", ACTION_EMERGENCY + 2), nullptr)));
}
void TbcShatteredHallsStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    (void)multipliers;
}
void TbcSteamvaultStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("o70 steam", NextAction::array(0, new NextAction("o70 steam", ACTION_RAID + 2), nullptr)));
}
void TbcSteamvaultStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    (void)multipliers;
}
void TbcBotanicaStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("o70 botanica", NextAction::array(0, new NextAction("o70 botanica", ACTION_RAID + 2), nullptr)));
}
void TbcBotanicaStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    (void)multipliers;
}
void TbcArcatrazStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("o70 arcatraz", NextAction::array(0, new NextAction("o70 arcatraz", ACTION_RAID + 2), nullptr)));
    triggers.push_back(new TriggerNode("o70 whirlwind", NextAction::array(0, new NextAction("o70 whirlwind", ACTION_EMERGENCY + 2), nullptr)));
    triggers.push_back(new TriggerNode("o70 interrupt", NextAction::array(0, new NextAction("o70 interrupt", ACTION_EMERGENCY + 2), nullptr)));
}
void TbcArcatrazStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    (void)multipliers;
}
void TbcBlackMorassStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("o70 escort", NextAction::array(0, new NextAction("o70 escort", ACTION_RAID + 2), nullptr)));
    triggers.push_back(new TriggerNode("o70 stop", NextAction::array(0, new NextAction("o70 stop", ACTION_EMERGENCY + 3), nullptr)));
}
void TbcBlackMorassStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new Outland70Multiplier(botAI));
}
