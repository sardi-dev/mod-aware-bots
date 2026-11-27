#include "TestHarness.h"
#include "DpsTargetPolicy.h"
TEST(dps_group_target_order_and_stickiness)
{
    using namespace DpsTargetPolicy;
    CHECK(Rank(true, true, true, true, true) == HealerAttacker);
    CHECK(Rank(false, true, true, true, true) == MemberAttacker);
    CHECK(Rank(false, false, true, true, true) == Skull);
    CHECK(Rank(false, false, false, true, true) == Cross);
    CHECK(Rank(false, false, false, false, true) == TankTarget);
    CHECK(Rank(false, false, false, false, false) == Existing);
    CHECK(Keep(true, 3999, 1000));
    CHECK(!Keep(true, 4000, 1000));
    CHECK(!Keep(false, 1001, 1000));
    CHECK(Keep(true, 5, 0xfffffff0u));
}

TEST(dps_pacified_mob_is_the_last_choice)
{
    using namespace DpsTargetPolicy;
    // Scarlet Halls: a pacified, leashed Angry Hound beside five Watchmen that hit the group.
    CHECK(PacifiedOrder(false, true) == 1);
    CHECK(PacifiedOrder(true, false) == -1);
    CHECK(PacifiedOrder(true, true) == 0);
    CHECK(PacifiedOrder(false, false) == 0);
}
