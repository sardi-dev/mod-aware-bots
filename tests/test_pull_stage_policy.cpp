#include "TestHarness.h"
#include "PullStagePolicy.h"

TEST(pull_stage_requires_a_pull_and_a_missing_or_hidden_target)
{
    using namespace PullStagePolicy;
    CHECK(ShouldStage(true, true, false, false));
    CHECK(ShouldStage(true, true, true, false));
    CHECK(!ShouldStage(true, true, true, true));
    CHECK(!ShouldStage(true, false, false, false));
    CHECK(!ShouldStage(false, true, false, false));
}

TEST(pull_stage_ranges_spread_and_threat)
{
    using namespace PullStagePolicy;
    CHECK_NEAR(RangedDistance(30.0f), 21.0f, 0.001f);
    CHECK(!Spread(2.99f));
    CHECK(Spread(3.0f));
    CHECK(!SafeDistance(false, 9.0f, 10.0f));
    CHECK(SafeDistance(false, 10.0f, 10.0f));
    CHECK(SafeDistance(true, 9.0f, 10.0f));
    CHECK_NEAR(SegmentDistance(-2, 1, 0, 2, 1, 0, 0, 0, 0), 1.0f, 0.001f);
    CHECK_NEAR(SegmentDistance(2, 0, 0, 3, 0, 0, 0, 0, 0), 2.0f, 0.001f);
    CHECK(BehindTank(2.0f, 0.0f, 1.0f, 0.0f));
    CHECK(!BehindTank(-2.0f, 0.0f, 1.0f, 0.0f));
}
