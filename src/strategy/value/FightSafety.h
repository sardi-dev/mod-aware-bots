#ifndef PLAYERBOT_FIGHT_SAFETY_H
#define PLAYERBOT_FIGHT_SAFETY_H

#include "FightSafetyPolicy.h"
#include "Playerbots.h"
#include "PlayerbotSpec.h"

namespace FightSafety
{
inline bool EngagedWithMember(Unit* target, Player* member)
{
    if (!member || member->FindMap() != target->FindMap())
        return false;
    Unit* victim = target->GetVictim();
    Pet* pet = member->GetPet();
    return victim == member || (pet && victim == pet) ||
        target->getThreatManager().getThreat(member) > 0.0f ||
        (pet && target->getThreatManager().getThreat(pet) > 0.0f);
}

inline bool Engaged(Player* bot, Unit* target)
{
    if (!target || !target->IsInCombat())
        return false;
    if (EngagedWithMember(target, bot))
        return true;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
            if (EngagedWithMember(target, ref->GetSource()))
                return true;
    return false;
}

inline bool SpreadTarget(Player* bot, Unit* target, Unit* current)
{
    if (!target)
        return false;
    // Threat lists apply to creatures; keep player combat targeting on its existing path.
    if (!target->ToCreature())
        return true;
    bool nearTank = false;
    if (Group* group = bot->GetGroup())
        for (GroupReference* ref = group->GetFirstMember(); ref; ref = ref->next())
        {
            Player* member = ref->GetSource();
            if (member && member->IsAlive() && PlayerBotSpec::IsTank(member) &&
                member->FindMap() == target->FindMap() && FightSafetyPolicy::NearFight(member->GetDistance(target)))
                nearTank = true;
        }
    // A distant unengaged current target cannot serve as the center of a fight.
    bool const nearCurrent = current && current->FindMap() == target->FindMap() && Engaged(bot, current) &&
        FightSafetyPolicy::NearFight(current->GetDistance(target));
    return FightSafetyPolicy::SpreadTargetAllowed(Engaged(bot, target), nearTank, nearCurrent);
}
}

#endif
