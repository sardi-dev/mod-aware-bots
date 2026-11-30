#pragma once

// Boss decisions for The Blood Furnace, The Slave Pens and Mana-Tombs, kept free of game objects so they can be tested.
namespace TbcOutlandPolicy
{
// Keli'dan's Burning Nova hits everything within 15 yd when its aura ends; 2 yd of slack for movement lag.
constexpr float NovaSafeDistance = 17.0f;
// Broggok's poison and Quagmirran's Poison Bolt Volley punish stacked ranged players.
constexpr float SpreadDistance = 10.0f;

inline unsigned MennuTotemPriority(unsigned entry)
{
    // The nova threatens the group first, followed by healing, roots and damage reduction.
    switch (entry)
    {
        case 18179: return 4;
        case 20208: return 3;
        case 18176: return 2;
        case 18177: return 1;
        default: return 0;
    }
}
inline bool FocusMennuTotem(bool dps, bool tank, bool encounter, unsigned priority, unsigned currentPriority)
{
    // Damage dealers switch only to a higher priority totem; the tank holds Mennu.
    return dps && !tank && encounter && priority > currentPriority;
}
inline float CloudSafeDistance(float radius)
{
    // Fall back to 8 yd when spell data has no radius, with movement slack in either case.
    return (radius > 0.0f ? radius : 8.0f) + 2.0f;
}
inline bool LeavePoisonCloud(float distance, float radius)
{
    // Every player, including the tank, must leave the damaging aura.
    return distance < CloudSafeDistance(radius);
}
inline bool RetreatNova(bool warning, float distance)
{
    // Fire Nova hits the tank too, and normal movement resumes when the warning ends.
    return warning && distance < NovaSafeDistance;
}
inline bool Spread(bool ranged, bool encounter, bool neighbor)
{
    return ranged && encounter && neighbor;
}
inline bool CloseTrio(float first, float second, float between)
{
    return first < SpreadDistance && second < SpreadDistance && between < SpreadDistance;
}
inline bool SpreadQuagmirran(bool ranged, bool dps, bool encounter, bool cluster)
{
    return ranged && dps && encounter && cluster;
}
inline bool WoundNeedsHeal(bool slavePens, bool tank, bool wound, float health)
{
    return slavePens && tank && wound && health < 100.0f;
}
inline unsigned WoundHealPriority(bool slavePens, bool tank, bool wound, float health, unsigned criticalHealth)
{
    return health >= criticalHealth && WoundNeedsHeal(slavePens, tank, wound, health) ? 20u : 0u;
}
inline bool PreferHealCandidate(bool critical, bool selectedCritical, unsigned score, unsigned selectedScore)
{
    return critical != selectedCritical ? critical : score < selectedScore;
}
inline bool BlockTargetedAction(bool protectedTarget, bool targetedAction)
{
    return protectedTarget && targetedAction;
}
inline bool RetreatFrost(bool ranged, bool encounter, float distance, float radius)
{
    // Shaffar's Frost Nova roots everyone in range; ranged players stay 2 yd outside it.
    return ranged && encounter && radius > 0.0f && distance < radius + 2.0f;
}
inline bool FocusBeacon(bool dps, bool tank, bool ranged, bool beacon)
{
    // Each Ethereal Beacon left alive turns into an Arcane Fiend, so ranged damage takes them first.
    return dps && !tank && ranged && beacon;
}
inline bool AvoidDominatedAlly(bool player, bool dominated)
{
    // The Maker's Domination charms a group member for a few seconds; hitting them only hurts the group.
    return player && dominated;
}
inline bool StopShell(bool targetBoss, bool shell)
{
    // Pandemonius's Dark Shell reflects damage back at the attacker while it lasts.
    return targetBoss && shell;
}
}
