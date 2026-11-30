#pragma once

namespace TbcAuchindounCotPolicy
{
inline bool FocusTraveler(bool dps, bool tank, bool ranged, bool encounter, bool available)
{
    // Travelers heal Vorpil if they reach him, while the tank must hold the boss.
    return dps && !tank && ranged && encounter && available;
}
inline bool ProtectTarget(bool thrall, bool player, bool chaos)
{
    // Thrall is the escort, and charmed players remain allies.
    return thrall || (player && chaos);
}
inline bool BlockHarm(bool protectedTarget, bool harmful)
{
    // Helpful spells must remain available to the protected target.
    return protectedTarget && harmful;
}
inline bool Retreat(bool danger, bool eligible, float distance, float safeDistance)
{
    // Movement ends as soon as the cast or aura ends.
    return danger && eligible && distance < safeDistance;
}
inline bool AvoidBreath(bool casting, bool tank, bool inFront)
{
    // Only non-tanks in the active frontal breath need to move.
    return casting && !tank && inFront;
}
inline bool InterruptHeal(bool castingHolyLight)
{
    // Interrupting Holy Light prevents Skarloc from recovering health.
    return castingHolyLight;
}
inline bool AssistEscort(bool attacker, bool valid, bool alreadyTarget)
{
    // An attack on Thrall threatens the escort and should be answered.
    return attacker && valid && !alreadyTarget;
}
}
