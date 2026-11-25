#include "TestHarness.h"
#include "TransportWalkPolicy.h"

TEST(quest_transport_stall_uses_active_time_and_resets_on_progress)
{
    using namespace TransportWalkPolicy;
    ActiveStallWatch watch;
    CHECK(!Stalled(watch, 100, 100, 1000, true, 120000));
    CHECK(!Stalled(watch, 100, 600100, 37000, true, 120000));
    CHECK(!Stalled(watch, 100, 900100, 121000, true, 120000));
    CHECK(Stalled(watch, 100, 900101, 121001, true, 120000));
    CHECK(!Stalled(watch, 900102, 900102, 121002, true, 120000));
    CHECK(!Stalled(watch, 900102, 1000000, 200000, true, 120000));
}

TEST(transport_stall_preserves_wall_time_for_other_trips)
{
    using namespace TransportWalkPolicy;
    ActiveStallWatch watch;
    CHECK(!Stalled(watch, 100, 120100, 10, false, 120000));
    CHECK(Stalled(watch, 100, 120101, 10, false, 120000));
    CHECK(!Stalled(watch, 100, 120101, 10, true, 120000));
    CHECK(Stalled(watch, 100, 250102, 120011, true, 120000));
}

TEST(quest_transport_stall_handles_clock_wrap)
{
    TransportWalkPolicy::ActiveStallWatch watch;
    CHECK(!TransportWalkPolicy::Stalled(watch, 5, 5, 0xfffffff0u, true, 100));
    CHECK(TransportWalkPolicy::Stalled(watch, 5, 200, 90, true, 100));
}
