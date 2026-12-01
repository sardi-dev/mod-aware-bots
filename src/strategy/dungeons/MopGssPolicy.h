#pragma once

// Pure decisions of the Gate of the Setting Sun strategy, kept free of game types so tests/run.sh can check them.
namespace MopGssPolicy
{
// Strafing Run: the lane stalkers carry 116298, which ticks 116297 (5 yd) every second. The damage radius lives on 116297,
// the aura 116298 has none, so a lookup on the aura fell back to a wider guess.
constexpr float STRAFE_BLAST_RADIUS = 5.0f;
constexpr float STRAFE_MARGIN = 1.5f;
constexpr float STRAFE_CLEAR_RADIUS = STRAFE_BLAST_RADIUS + STRAFE_MARGIN;

// The guess the lookup used to fall back to (6 yd plus the margin).
constexpr float STRAFE_OLD_CLEAR_RADIUS = 6.0f + STRAFE_MARGIN;
}  // namespace MopGssPolicy
