#pragma once

// Pure decisions of the Shado-Pan Monastery strategy, kept free of game types so tests/run.sh can check them.
namespace MopSpmPolicy
{
constexpr float PI = 3.14159265f;

// The core takes every cone-target spell (the Azure Serpent's Lightning Breath 102572, Snowdrift's Fists of Fury 106854) as
// a quarter turn in front of the caster, 45 degrees to each side (Spell::SelectImplicitConeTargets), whatever angle the
// spell data holds. Both bosses stay locked on their victim for the channel, so only a margin is added.
constexpr float CORE_CONE_HALF_ARC = PI / 4.0f;
constexpr float CONE_MARGIN = 0.15f;
constexpr float LIGHTNING_BREATH_HALF_ANGLE = CORE_CONE_HALF_ARC + CONE_MARGIN;
constexpr float FISTS_HALF_ANGLE = CORE_CONE_HALF_ARC + CONE_MARGIN;

// Parry Stance (106454): every attack made against Master Snowdrift misses and is answered with Quivering Palm or Flying
// Kick. Only a harmful action aimed at him is held; heals, buffs, cleanses and attacks on his students go on.
constexpr bool BlockParryHit(bool parryActive, bool harmful, bool aimedAtSnowdrift)
{
    return parryActive && harmful && aimedAtSnowdrift;
}
}  // namespace MopSpmPolicy
