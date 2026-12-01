#include "TestHarness.h"
#include "../src/strategy/dungeons/MopSpmPolicy.h"

TEST(mop_spm_cones_are_what_the_core_hits)
{
    using namespace MopSpmPolicy;
    // 34 and 42 degrees were the old rules; the core hits 45 degrees to each side.
    CHECK(LIGHTNING_BREATH_HALF_ANGLE > 45.0f * PI / 180.0f);
    CHECK(FISTS_HALF_ANGLE > 45.0f * PI / 180.0f);
    CHECK(LIGHTNING_BREATH_HALF_ANGLE < PI / 2.0f);
    CHECK(FISTS_HALF_ANGLE < PI / 2.0f);
}

TEST(mop_spm_parry_stance_holds_only_harm_aimed_at_snowdrift)
{
    using namespace MopSpmPolicy;
    CHECK(BlockParryHit(true, true, true));
    CHECK(!BlockParryHit(true, false, true));    // a heal or buff on anyone
    CHECK(!BlockParryHit(true, true, false));    // a spell on a student, or a cleanse / interrupt on another target
    CHECK(!BlockParryHit(false, true, true));    // no stance: nothing is held
}
