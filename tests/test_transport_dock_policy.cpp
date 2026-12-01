#include "TestHarness.h"
#include "TransportDockPolicy.h"

using namespace TransportDockPolicy;

TEST(a_boat_without_a_transports_row_does_not_run_but_elevators_and_instance_transports_do)
{
    CHECK(!RunsOnThisCore(true, false, false));   // Moonspray 176244 on a continent
    CHECK(RunsOnThisCore(true, false, true));
    CHECK(RunsOnThisCore(true, true, false));     // script-made gunship in an instance
    CHECK(RunsOnThisCore(false, false, false));   // elevator 206608: a gameobject spawn, no transports row
}

TEST(a_dock_wait_for_a_transport_that_is_not_found_gives_up_after_a_minute)
{
    CHECK(!GiveUpOnMissing(true, kMissingGiveUpMs - 1));
    CHECK(GiveUpOnMissing(true, kMissingGiveUpMs));
    CHECK(!GiveUpOnMissing(false, 12u * 60u * 1000u));
}

TEST(three_timeouts_inside_the_window_block_the_transport_for_two_hours)
{
    DockFailureMemory memory;
    uint32_t const t0 = 1000;
    memory.RecordTimeout(206608, t0);
    memory.RecordTimeout(206608, t0 + 1000);
    CHECK(!memory.Blocked(206608, t0 + 2000));
    memory.RecordTimeout(206608, t0 + 2000);
    CHECK(memory.Blocked(206608, t0 + 3000));
    CHECK(!memory.Blocked(176244, t0 + 3000));
    CHECK(memory.Blocked(206608, t0 + 2000 + kBlockMs - 1));
    CHECK(!memory.Blocked(206608, t0 + 2000 + kBlockMs));
}

TEST(timeouts_spread_over_more_than_the_window_do_not_block)
{
    DockFailureMemory memory;
    memory.RecordTimeout(20652, 5000);
    memory.RecordTimeout(20652, 5000 + kFailureWindowMs + 1);
    memory.RecordTimeout(20652, 5000 + kFailureWindowMs + 2);
    CHECK(!memory.Blocked(20652, 5000 + kFailureWindowMs + 3));
}

TEST(a_transport_that_is_missing_is_blocked_at_once_and_the_timer_wraps_safely)
{
    DockFailureMemory memory;
    uint32_t const nearWrap = 0xFFFFFFF0u;
    memory.RecordMissing(176244, nearWrap);
    CHECK(memory.Blocked(176244, nearWrap + 100u));          // wraps past zero
    CHECK(!memory.Blocked(176244, nearWrap + kBlockMs + 1u));
}
