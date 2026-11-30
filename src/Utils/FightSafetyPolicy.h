#ifndef FIGHT_SAFETY_POLICY_H
#define FIGHT_SAFETY_POLICY_H

namespace FightSafetyPolicy
{
inline bool IsLivingOtherTank(bool isTank, bool alive, bool isHunter)
{
    return isTank && alive && !isHunter;
}

inline bool PetTauntEnabled(bool hasLivingOtherTank)
{
    return !hasLivingOtherTank;
}

inline bool NearFight(float distance)
{
    return distance >= 0.0f && distance <= 30.0f;
}

inline bool SpreadTargetAllowed(bool engagedWithGroup, bool nearTank, bool nearCurrentTarget)
{
    return engagedWithGroup && (nearTank || nearCurrentTarget);
}
}

#endif
