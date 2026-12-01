#pragma once

// Pure decisions of the Stormstout Brewery strategy, kept free of game types so tests/run.sh can check them.
namespace MopSsbPolicy
{
constexpr float PI = 3.14159265f;

// The core takes every cone-target spell (Ground Pound 106808, Carrot Breath 112945, Gushing Brew 106560) as a quarter
// turn in front of the caster, 45 degrees to each side (Spell::SelectImplicitConeTargets). The cone angles of the spell
// data (35, 20 and 10 degrees) are not read, so a bot standing at the edge of those is inside what the core hits.
constexpr float CORE_CONE_HALF_ARC = PI / 4.0f;

constexpr float ConeHalfAngle(float turnPerSecond, float leadSeconds, float margin)
{
    return CORE_CONE_HALF_ARC + turnPerSecond * leadSeconds + margin;
}

// Ground Pound: the boss locks its facing on the victim for the whole channel, so only the victim's own sidestep moves it.
constexpr float GROUND_POUND_MARGIN = 0.15f;
constexpr float GROUND_POUND_HALF_ANGLE = ConeHalfAngle(0.0f, 0.0f, GROUND_POUND_MARGIN);

// Carrot Breath: Hoptallus faces a tracking stalker that walks a half circle in 16 steps (about 0.35 s each at the
// stalker's run speed), so the beam turns about 0.55 rad a second.
constexpr float CARROT_SWEEP_PER_SECOND = 0.55f;
constexpr float REACTION_SECONDS = 0.6f;
constexpr float CARROT_MARGIN = 0.1f;
constexpr float CARROT_HALF_ANGLE = ConeHalfAngle(CARROT_SWEEP_PER_SECOND, REACTION_SECONDS, CARROT_MARGIN);

// Gushing Brew: the two stalkers ride the bloated player and turn with him as he runs.
constexpr float BLOAT_MARGIN = 0.35f;
constexpr float BLOAT_HALF_ANGLE = ConeHalfAngle(0.0f, 0.0f, BLOAT_MARGIN);

// A player standing off the axis by `offAxis` radians is hit by a cone of `halfArc` (the core's own test).
constexpr bool CoreConeHits(float offAxis, float halfArc = CORE_CONE_HALF_ARC)
{
    return (offAxis < 0.0f ? -offAxis : offAxis) <= halfArc;
}
}  // namespace MopSsbPolicy
