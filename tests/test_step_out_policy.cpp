#include "TestHarness.h"
#include "StepOutPolicy.h"

using namespace StepOutPolicy;

TEST(step_out_hops_onto_the_floor_beside_a_sunken_pocket)
{
    // Shado-Pan build 79: the tank at (3596.8, 2734.4, 766.1), the nearest point of the leader's mesh 1.7 yd away and
    // 1.0 yd up, the sight line blocked at that range.
    CHECK(Judge(1.7f, 1.0f, false) == Verdict::HOP);
    CHECK(Judge(1.7f, 1.0f, true) == Verdict::HOP);
}

TEST(step_out_needs_a_clear_line_beyond_a_short_step)
{
    CHECK(Judge(BLIND_HOP_YARDS + 0.5f, 0.5f, false) == Verdict::NO_SIGHT);
    CHECK(Judge(BLIND_HOP_YARDS + 0.5f, 0.5f, true) == Verdict::HOP);
    CHECK(Judge(BLIND_HOP_YARDS, 0.5f, false) == Verdict::HOP);
}

TEST(step_out_never_hops_blind_to_another_floor)
{
    // Review of fb49dc4: the leader's partial path can end almost straight below the bot (an upper floor); without a
    // clear line that is a jump through the floor.
    CHECK(Judge(1.0f, -5.0f, false) == Verdict::NO_SIGHT);
    CHECK(Judge(1.0f, -BLIND_HOP_MAX_DZ, false) == Verdict::NO_SIGHT);
    CHECK(Judge(1.0f, BLIND_HOP_MAX_DZ, false) == Verdict::NO_SIGHT);
    CHECK(Judge(1.0f, -5.0f, true) == Verdict::HOP);
    // The Shado-Pan pocket: 1 yd below the floor.
    CHECK(Judge(1.7f, 1.0f, false) == Verdict::HOP);
}

TEST(step_out_is_a_hop_not_a_climb_or_a_long_jump)
{
    CHECK(Judge(MAX_FLAT_YARDS + 0.1f, 0.0f, true) == Verdict::TOO_FAR);
    CHECK(Judge(2.0f, MAX_RISE_YARDS + 0.1f, true) == Verdict::TOO_HIGH);
    CHECK(Judge(2.0f, -(MAX_DROP_YARDS + 0.1f), true) == Verdict::TOO_LOW);
    CHECK(Judge(2.0f, -MAX_DROP_YARDS, true) == Verdict::HOP);
    CHECK(VerdictText(Verdict::HOP)[0] == 'h');
}

TEST(step_out_tries_from_the_side_step_stage_three_times_ten_seconds_apart)
{
    State state;
    CHECK(!Due(state, AFTER_SECONDS - 1, 1000));
    CHECK(Due(state, AFTER_SECONDS, 1000));
    NoteTry(state, 1000);
    CHECK(!Due(state, AFTER_SECONDS + 5, 1005));
    CHECK(Due(state, AFTER_SECONDS + 10, 1000 + RETRY_SECONDS));
    NoteTry(state, 1000 + RETRY_SECONDS);
    NoteTry(state, 1000 + 2 * RETRY_SECONDS);
    CHECK(state.tries == MAX_TRIES);
    CHECK(!Due(state, 600, 5000));
}
