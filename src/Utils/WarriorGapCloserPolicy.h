#ifndef WARRIOR_GAP_CLOSER_POLICY_H
#define WARRIOR_GAP_CLOSER_POLICY_H

namespace WarriorGapCloserPolicy
{
constexpr float TANK_REACH_YARDS = 10.0f;
constexpr float LANDING_CLEARANCE_YARDS = 15.0f;
inline bool Allowed(bool hasTank, bool botIsTank, bool victimIsTank, bool tankTarget, bool tankTargetEngaged,
                    bool skull, bool attacksHealer, bool interveneOnHealer, bool nearTank, bool landingClear)
{
    if (interveneOnHealer)
        return !hasTank || botIsTank || attacksHealer;
    if (!hasTank)
        return true;
    return nearTank && landingClear &&
           (botIsTank || ((skull || tankTarget) && (victimIsTank || tankTargetEngaged)));
}
}
#endif
