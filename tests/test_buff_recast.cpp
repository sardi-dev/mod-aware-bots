#include "TestHarness.h"
#include "BuffRecastPolicy.h"

TEST(buff_recast_same_target_waits)
{
    CHECK(!BuffRecastPolicy::RecastAllowed(true, 4));
    CHECK(!BuffRecastPolicy::RecastAllowed(true, 29));
    CHECK(BuffRecastPolicy::RecastAllowed(true, 30));
}
TEST(buff_recast_other_target_is_free)
{
    CHECK(BuffRecastPolicy::RecastAllowed(false, 0));
    CHECK(BuffRecastPolicy::RecastAllowed(false, 0, 5));
}

// Slave Pens, 2026-11-30: Blessing of Might went to the leader every 30 s for the whole run and the aura never showed.
TEST(buff_recast_delay_doubles_to_the_ceiling)
{
    CHECK(BuffRecastPolicy::RecastDelaySeconds(0) == 30);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(1) == 60);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(2) == 120);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(3) == 240);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(4) == 480);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(5) == 600);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(40) == 600);
}
TEST(buff_recast_same_target_waits_longer_after_a_miss)
{
    CHECK(!BuffRecastPolicy::RecastAllowed(true, 59, 1));
    CHECK(BuffRecastPolicy::RecastAllowed(true, 60, 1));
    CHECK(!BuffRecastPolicy::RecastAllowed(true, 599, 9));
    CHECK(BuffRecastPolicy::RecastAllowed(true, 600, 9));
}
// The run's 8.5 minutes on one member: the old fixed wait cast 17 times, the doubling wait casts 5 times.
TEST(buff_recast_casts_in_the_slave_pens_run_drop_from_17_to_5)
{
    int casts = 0;
    unsigned missed = 0;
    time_t lastAt = -1000;
    bool first = true;
    for (time_t now = 0; now < 510; ++now)
    {
        if (!BuffRecastPolicy::RecastAllowed(!first, now - lastAt, missed))
            continue;
        missed = BuffRecastPolicy::MissedCastsAfterCast(!first, now - lastAt, missed);
        lastAt = now;
        first = false;
        ++casts;
    }
    CHECK(casts == 5);
}
TEST(buff_recast_retries_remain_at_ceiling)
{
    CHECK(BuffRecastPolicy::MissedCastsAfterCast(true, 30, 0) == 1u);
    CHECK(BuffRecastPolicy::MissedCastsAfterCast(true, 90, 3) == 4u);
    CHECK(BuffRecastPolicy::MissedCastsAfterCast(true, 600, 5) == 5u);
    CHECK(BuffRecastPolicy::MissedCastsAfterCast(true, 1200, 50) == 5u);
    CHECK(BuffRecastPolicy::RecastDelaySeconds(BuffRecastPolicy::MissedCastsAfterCast(true, 600, 5)) == 600);
    CHECK(BuffRecastPolicy::MissedCastsAfterCast(false, 5, 5) == 0u);
}
// 5 percent of an 880 mana pool is 44: a paladin under 60 percent keeps the mana for heals.
TEST(buff_recast_blessing_needs_mana)
{
    CHECK(BuffRecastPolicy::ManaAllowsBlessing(100));
    CHECK(BuffRecastPolicy::ManaAllowsBlessing(60));
    CHECK(!BuffRecastPolicy::ManaAllowsBlessing(59));
    CHECK(!BuffRecastPolicy::ManaAllowsBlessing(0));
}
