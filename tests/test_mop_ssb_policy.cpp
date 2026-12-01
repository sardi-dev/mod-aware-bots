#include "TestHarness.h"
#include "../src/strategy/dungeons/MopSsbPolicy.h"

TEST(mop_ssb_cones_cover_what_the_core_hits)
{
    using namespace MopSsbPolicy;
    // The core hits 45 degrees to each side for every cone-target spell; the spell data's 35, 20 and 10 degrees are not used.
    CHECK(CoreConeHits(40.0f * PI / 180.0f));
    CHECK(CoreConeHits(-44.0f * PI / 180.0f));
    CHECK(!CoreConeHits(50.0f * PI / 180.0f));
    // A bot at the edge of the old Ground Pound margin (38 degrees) was inside the cone.
    CHECK(GROUND_POUND_HALF_ANGLE > 40.0f * PI / 180.0f);
    CHECK(GROUND_POUND_HALF_ANGLE > CORE_CONE_HALF_ARC);
    CHECK(CARROT_HALF_ANGLE > 28.0f * PI / 180.0f);
    CHECK(CARROT_HALF_ANGLE > GROUND_POUND_HALF_ANGLE);   // the breath sweeps, the pound is locked on the victim
    CHECK(BLOAT_HALF_ANGLE > CORE_CONE_HALF_ARC);
    // None of them may reach the back half: a bot behind the caster must stay free to stand there.
    CHECK(GROUND_POUND_HALF_ANGLE < PI / 2.0f);
    CHECK(CARROT_HALF_ANGLE < PI / 2.0f + 0.2f);
    CHECK(BLOAT_HALF_ANGLE < PI / 2.0f);
}

TEST(mop_ssb_carrot_breath_lead_follows_the_sweep)
{
    using namespace MopSsbPolicy;
    CHECK_NEAR(ConeHalfAngle(0.55f, 0.6f, 0.1f), CORE_CONE_HALF_ARC + 0.33f + 0.1f, 0.001f);
    CHECK_NEAR(ConeHalfAngle(0.0f, 0.0f, 0.0f), CORE_CONE_HALF_ARC, 0.0001f);
    CHECK(ConeHalfAngle(1.0f, 0.6f, 0.0f) > ConeHalfAngle(0.5f, 0.6f, 0.0f));
}
