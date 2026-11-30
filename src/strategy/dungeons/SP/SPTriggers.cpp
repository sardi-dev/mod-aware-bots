#include "SPTriggers.h"
#include "SPShared.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"

bool SpSpreadTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(SPShared::QUAGMIRRAN, 80.0f, true);
    return TbcOutlandPolicy::Spread(PlayerBotSpec::IsRanged(bot), boss && boss->IsInCombat(), EncounterHelpers::GetNearestPlayerInRadius(bot, TbcOutlandPolicy::SpreadDistance));
}

bool SpFrontalTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(SPShared::QUAGMIRRAN, 80.0f, true);
    return boss && TbcOutlandPolicy::AvoidFrontal(PlayerBotSpec::IsTank(bot), boss->IsInCombat(), boss->HasInArc(3.14159f, bot));
}

bool SpTotemTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(SPShared::MENNU, 100.0f, true);
    Unit* totem = SPShared::PriorityTotem(bot);
    Unit* current = AI_VALUE(Unit*, "current target");
    unsigned const priority = totem ? TbcOutlandPolicy::MennuTotemPriority(totem->GetEntry()) : 0;
    unsigned const currentPriority = current && current->IsAlive() ? TbcOutlandPolicy::MennuTotemPriority(current->GetEntry()) : 0;
    return TbcOutlandPolicy::FocusMennuTotem(PlayerBotSpec::IsDps(bot), PlayerBotSpec::IsTank(bot), boss && boss->IsInCombat(), priority, currentPriority);
}
