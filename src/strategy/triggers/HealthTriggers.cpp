#include "HealthTriggers.h"

#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "SPShared.h"

bool HealthInRangeTrigger::IsActive()
{
    return ValueInRangeTrigger::IsActive() && !AI_VALUE2(bool, "dead", GetTargetName());
}

float HealthInRangeTrigger::GetValue() { return AI_VALUE2(uint8, "health", GetTargetName()); }

bool PartyMemberDeadTrigger::IsActive() { return GetTarget(); }

bool CombatPartyMemberDeadTrigger::IsActive() { return GetTarget(); }

bool DeadTrigger::IsActive() { return AI_VALUE2(bool, "dead", GetTargetName()); }

bool AoeHealTrigger::IsActive() { return AI_VALUE2(uint8, "aoe heal", type) >= count; }

bool HealerLowManaTrigger::IsActive()
{
    Unit* target = GetTarget();
    if (!target)
        return false;

    return BotGetPowerPct(target, POWER_MANA) < sPlayerbotAIConfig->lowMana;
}

bool AoeInGroupTrigger::IsActive()
{
    int32 member = botAI->GetNearGroupMemberCount();
    if (member < 5)
        return false;
    int threshold = member * 0.5;
    if (member <= 5)
        threshold = 3;
    else if (member <= 10)
        threshold = std::min(threshold, 5);
    else if (member <= 25)
        threshold = std::min(threshold, 10);
    else
        threshold = std::min(threshold, 15);

    return AI_VALUE2(uint8, "aoe heal", type) >= threshold;
}
// Grievous Wound remains until the tank reaches full health.
bool PartyMemberAlmostFullHealthTrigger::IsActive()
{
    if (PartyMemberLowHealthTrigger::IsActive())
        return true;
    Unit* target = GetTarget();
    Player* player = target ? target->ToPlayer() : nullptr;
    return player && player->IsAlive() && TbcOutlandPolicy::WoundNeedsHeal(
        bot->GetMapId() == SPShared::MAP_ID, PlayerBotSpec::IsTank(player),
        player->HasAura(SPShared::GRIEVOUS_WOUND) || player->HasAura(SPShared::GRIEVOUS_WOUND_H), player->GetHealthPct());
}
