#ifndef WARRIOR_GAP_CLOSER_POLICY_H
#define WARRIOR_GAP_CLOSER_POLICY_H

namespace WarriorGapCloserPolicy
{
inline bool Allowed(bool hasTank, bool botIsTank, bool victimIsTank, bool tankTarget, bool tankTargetEngaged,
                    bool skull, bool attacksHealer, bool interveneOnHealer)
{
    if (!hasTank || botIsTank)
        return true;
    if (interveneOnHealer)
        return attacksHealer;
    return (skull || tankTarget) && (victimIsTank || tankTargetEngaged);
}
}
#endif
