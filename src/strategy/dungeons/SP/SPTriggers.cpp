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
