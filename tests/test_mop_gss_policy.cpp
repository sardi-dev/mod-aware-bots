#include "TestHarness.h"
#include "../src/strategy/dungeons/MopGssPolicy.h"

TEST(mop_gss_strafing_run_clearance_is_the_blast_radius_plus_margin)
{
    using namespace MopGssPolicy;
    CHECK_NEAR(STRAFE_BLAST_RADIUS, 5.0f, 0.001f);
    CHECK_NEAR(STRAFE_CLEAR_RADIUS, 6.5f, 0.001f);
    // The lookup on the aura (no radius) kept the bots 1 yd further out than the blast needs.
    CHECK(STRAFE_CLEAR_RADIUS < STRAFE_OLD_CLEAR_RADIUS);
    CHECK(STRAFE_CLEAR_RADIUS > STRAFE_BLAST_RADIUS);
}
