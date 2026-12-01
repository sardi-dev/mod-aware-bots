#pragma once

// Pure decisions of the Mogu'shan Palace strategy, kept free of game types so tests/run.sh can check them.
namespace MopMspPolicy
{
constexpr float PI = 3.14159265f;

// The core takes every cone-target spell (Kuai's Shockwave 119922 and its growing copies, Xin's Ground Slam 119684) as a
// quarter turn in front of the caster, 45 degrees to each side (Spell::SelectImplicitConeTargets), whatever angle the spell
// data holds. Kuai is locked on the picked player for the whole channel (PrepareChanneledCast), so only a margin is added.
constexpr float CORE_CONE_HALF_ARC = PI / 4.0f;
constexpr float SHOCKWAVE_MARGIN = 0.15f;
constexpr float SHOCKWAVE_HALF_ANGLE = CORE_CONE_HALF_ARC + SHOCKWAVE_MARGIN;

// Conflagrate (120160) ends after 5 s by casting 120165, which puts the aura on players within 5 yd of the carrier.
constexpr float CONFLAGRATE_SPREAD_RADIUS = 5.0f;
constexpr float CONFLAGRATE_MARGIN = 0.5f;
constexpr float CONFLAGRATE_CLEAR_RADIUS = CONFLAGRATE_SPREAD_RADIUS + CONFLAGRATE_MARGIN;

// Xin's animated axes whirl (119373 ticks 119374, 6 yd).
constexpr float AXE_WHIRL_RADIUS = 6.0f;

constexpr bool WithinConflagrateSpread(float distance)
{
    return distance < CONFLAGRATE_CLEAR_RADIUS;
}
}  // namespace MopMspPolicy
