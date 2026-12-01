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

// Rising Hate (107356): Taran Zhu's channel that adds Hatred for everybody every second; the channel data carries the
// interrupt bit, so a ready interrupt stops it. Only while he is channelling it.
constexpr bool InterruptRisingHate(bool tarZhuChannelsIt, bool hasReadyInterrupt)
{
    return tarZhuChannelsIt && hasReadyInterrupt;
}

// The Parry Stance stop acts only on a bot that is hitting Snowdrift: a melee swing or auto shot at him, or a harmful cast
// aimed at him. A heal, a cure or an attack on his students is left alone.
constexpr bool StopSwingForParry(bool parryActive, bool victimIsSnowdrift)
{
    return parryActive && victimIsSnowdrift;
}

constexpr bool StopCastForParry(bool parryActive, bool castIsHarmful, bool castAimedAtSnowdrift)
{
    return parryActive && castIsHarmful && castAimedAtSnowdrift;
}

// Parry Stance (106454): every attack made against Master Snowdrift misses and is answered with Quivering Palm or Flying
// Kick. Only a harmful action aimed at him is held; heals, buffs, cleanses and attacks on his students go on.
constexpr bool BlockParryHit(bool parryActive, bool harmful, bool aimedAtSnowdrift)
{
    return parryActive && harmful && aimedAtSnowdrift;
}
}  // namespace MopSpmPolicy
