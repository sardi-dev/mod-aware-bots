#pragma once

// Boss decisions for The Blood Furnace, The Slave Pens and Mana-Tombs, kept free of game objects so they can be tested.
namespace TbcOutlandPolicy
{
// Keli'dan's Burning Nova hits everything within 15 yd when its aura ends; 2 yd of slack for movement lag.
constexpr float NovaSafeDistance = 17.0f;
// Broggok's poison and Quagmirran's Poison Bolt Volley punish stacked ranged players.
constexpr float SpreadDistance = 10.0f;

inline bool RetreatNova(bool tank, bool warning, float distance)
{
    // The tank holds Keli'dan in place; everyone else leaves while the Nova aura is up.
    return !tank && warning && distance < NovaSafeDistance;
}
inline bool Spread(bool ranged, bool encounter, bool neighbor)
{
    return ranged && encounter && neighbor;
}
inline unsigned WoundHealPriority(bool slavePens, bool tank, bool wound, unsigned health)
{
    // Rokmar's Grievous Wound bleeds until the target is healed to full, so a wounded tank goes first.
    return slavePens && tank && wound && health < 95 ? 20u : 0u;
}
inline bool AvoidFrontal(bool tank, bool encounter, bool inFront)
{
    // Quagmirran's Acid Spray is a frontal cone: only the tank stands in front.
    return !tank && encounter && inFront;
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
