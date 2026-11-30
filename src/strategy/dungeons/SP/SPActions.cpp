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

Unit* SPShared::PriorityTotem(Player* bot)
{
    unsigned const entries[] = {18179, 20208, 18176, 18177};
    Unit* best = nullptr;
    unsigned bestPriority = 0;
    for (unsigned entry : entries)
    {
        Unit* totem = bot->FindNearestCreature(entry, 100.0f, true);
        unsigned const priority = TbcOutlandPolicy::MennuTotemPriority(entry);
        if (totem && priority > bestPriority)
        {
            best = totem;
            bestPriority = priority;
        }
    }
    return best;
}

bool SpTotemAction::Execute(Event)
{
    Unit* boss = bot->FindNearestCreature(SPShared::MENNU, 100.0f, true);
    Unit* totem = SPShared::PriorityTotem(bot);
    Unit* current = AI_VALUE(Unit*, "current target");
    unsigned const priority = totem ? TbcOutlandPolicy::MennuTotemPriority(totem->GetEntry()) : 0;
    unsigned const currentPriority = current && current->IsAlive() ? TbcOutlandPolicy::MennuTotemPriority(current->GetEntry()) : 0;
    return TbcOutlandPolicy::FocusMennuTotem(PlayerBotSpec::IsDps(bot), PlayerBotSpec::IsTank(bot), boss && boss->IsInCombat(), priority, currentPriority) && Attack(totem);
}
