#include "TestHarness.h"
#include "ZeroHealthPolicy.h"

using namespace ZeroHealthPolicy;

TEST(zero_health_only_a_living_unit_at_zero_is_stuck)
{
    CHECK(Stuck(true, 0));
    CHECK(!Stuck(true, 1));
    CHECK(!Stuck(true, 3743));
    // A dead player holds zero health on the normal path.
    CHECK(!Stuck(false, 0));
    CHECK(!Stuck(false, 1));
}

TEST(zero_health_acts_once_per_gap_per_bot)
{
    CHECK(Due(0, 5));
    CHECK(!Due(1000, 1000 + ACT_GAP_MS - 1));
    CHECK(Due(1000, 1000 + ACT_GAP_MS));
}

TEST(zero_health_gap_runs_on_wrapping_milliseconds)
{
    CHECK(!Due(4294967000u, 100));
    CHECK(Due(4294967000u, 4294967000u + ACT_GAP_MS));
}
