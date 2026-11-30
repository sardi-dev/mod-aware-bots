#include "SPTriggers.h"
#include "SPShared.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"
#include "TbcOutlandPolicy.h"
#include "Group.h"

bool SpSpreadTrigger::IsActive()
{
    Unit* boss = bot->FindNearestCreature(SPShared::QUAGMIRRAN, 80.0f, true);
    Group* group = bot->GetGroup();
    if (!TbcOutlandPolicy::SpreadQuagmirran(PlayerBotSpec::IsRanged(bot), PlayerBotSpec::IsDps(bot),
            boss && boss->IsInCombat(), group != nullptr))
        return false;
    // Three members must be mutually close, so a pair does not keep moving throughout the fight.
    for (GroupReference* first = group->GetFirstMember(); first; first = first->next())
    {
        Player* a = first->GetSource();
        if (!a || a == bot || !a->IsAlive() || !a->IsInWorld() || a->GetMapId() != bot->GetMapId() ||
            bot->GetDistance2d(a) >= TbcOutlandPolicy::SpreadDistance)
            continue;
        for (GroupReference* second = first->next(); second; second = second->next())
        {
            Player* b = second->GetSource();
            if (b && b != bot && b->IsAlive() && b->IsInWorld() && b->GetMapId() == bot->GetMapId() &&
                TbcOutlandPolicy::CloseTrio(bot->GetDistance2d(a), bot->GetDistance2d(b), a->GetDistance2d(b)))
                return true;
        }
    }
    return false;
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
