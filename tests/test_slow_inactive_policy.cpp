/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "SlowInactivePolicy.h"
#include "TestHarness.h"

TEST(slow_inactive_only_idle_bots_on_listed_maps)
{
    using SlowInactivePolicy::Slow;
    std::vector<uint32_t> const outland{530};
    std::vector<uint32_t> const all{};
    CHECK(Slow(true, outland, 530, true, false, false, false));
    CHECK(!Slow(true, outland, 0, true, false, false, false));    // not a pilot map
    CHECK(Slow(true, all, 0, true, false, false, false));         // empty list: every map
    CHECK(!Slow(false, all, 0, true, false, false, false));       // switch off
    CHECK(!Slow(true, all, 0, false, false, false, false));       // a real player's session
    CHECK(!Slow(true, all, 0, true, true, false, false));         // active (a rule or the rotation)
    CHECK(!Slow(true, all, 0, true, false, true, false));         // fighting right now
    CHECK(!Slow(true, all, 0, true, false, false, true));         // a pet or a summon
}
