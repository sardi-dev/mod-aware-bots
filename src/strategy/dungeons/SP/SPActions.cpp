#include "SPActions.h"
#include "SPShared.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "EncounterHelpers.h"
#include <cmath>

bool SpSpreadAction::Execute(Event)
{
    Player* near = EncounterHelpers::GetNearestPlayerInRadius(bot, TbcOutlandPolicy::SpreadDistance);
    return near && FleePosition(*near, TbcOutlandPolicy::SpreadDistance);
}

bool SpFrontalAction::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(SPShared::QUAGMIRRAN, 80.0f, true);
    if (!boss || !TbcOutlandPolicy::AvoidFrontal(PlayerBotSpec::IsTank(bot), boss->IsInCombat(), boss->HasInArc(3.14159f, bot)))
        return false;
    float const angle = boss->GetOrientation() + 3.14159f;
    float const distance = bot->GetDistance2d(boss);
    float const x = boss->GetPositionX() + std::cos(angle) * distance;
    float const y = boss->GetPositionY() + std::sin(angle) * distance;
    return MoveTo(bot->GetMapId(), x, y, bot->GetPositionZ(), false, false, false, false, MovementPriority::MOVEMENT_COMBAT);
}
