#include "TestHarness.h"
#include "../src/strategy/dungeons/MopMspPolicy.h"

TEST(mop_msp_shockwave_cone_is_what_the_core_hits)
{
    using namespace MopMspPolicy;
    // The old rule used 30 degrees; the core hits 45 to each side of Kuai.
    CHECK(SHOCKWAVE_HALF_ANGLE > 40.0f * PI / 180.0f);
    CHECK(SHOCKWAVE_HALF_ANGLE > CORE_CONE_HALF_ARC);
    CHECK(SHOCKWAVE_HALF_ANGLE < PI / 2.0f);
}

TEST(mop_msp_conflagrate_clears_the_five_yard_spread)
{
    using namespace MopMspPolicy;
    CHECK_NEAR(CONFLAGRATE_SPREAD_RADIUS, 5.0f, 0.001f);
    CHECK(WithinConflagrateSpread(5.4f));
    CHECK(!WithinConflagrateSpread(CONFLAGRATE_CLEAR_RADIUS));
    // The clearance is a step beyond the spread, but nowhere near the 8 yd the old rule kept.
    CHECK(CONFLAGRATE_CLEAR_RADIUS > CONFLAGRATE_SPREAD_RADIUS);
    CHECK(CONFLAGRATE_CLEAR_RADIUS < 8.0f);
}

TEST(mop_msp_axe_whirl_radius_is_the_damage_spell_radius)
{
    CHECK_NEAR(MopMspPolicy::AXE_WHIRL_RADIUS, 6.0f, 0.001f);
}
