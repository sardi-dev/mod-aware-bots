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

TEST(dps_target_pick_is_the_same_for_equal_ranks)
{
    using namespace DpsTargetPolicy;
    // Two mobs on the healer, listed in either order (the candidates came out of a set ordered by pointer).
    Candidate const weak{ HealerAttacker, 1200, 30.0f, 9 };
    Candidate const strong{ HealerAttacker, 9000, 5.0f, 4 };
    CHECK(PreferOver(weak, strong));
    CHECK(!PreferOver(strong, weak));
    // Equal health: the nearer one.
    Candidate const near{ MemberAttacker, 5000, 8.0f, 7 };
    Candidate const far{ MemberAttacker, 5000, 25.0f, 3 };
    CHECK(PreferOver(near, far));
    CHECK(!PreferOver(far, near));
    // Everything equal: the lower guid, never both or neither.
    Candidate const first{ Skull, 5000, 8.0f, 3 };
    Candidate const second{ Skull, 5000, 8.0f, 7 };
    CHECK(PreferOver(first, second));
    CHECK(!PreferOver(second, first));
    CHECK(!PreferOver(first, first));
}

TEST(dps_target_pick_keeps_the_rank_order_before_health)
{
    using namespace DpsTargetPolicy;
    // A skull with full health still comes before a cross about to die, and a mob on the healer before the skull.
    CHECK(PreferOver(Candidate{ Skull, 90000, 40.0f, 8 }, Candidate{ Cross, 10, 1.0f, 2 }));
    CHECK(PreferOver(Candidate{ HealerAttacker, 90000, 40.0f, 8 }, Candidate{ Skull, 10, 1.0f, 2 }));
    CHECK(PreferOver(Candidate{ MemberAttacker, 90000, 40.0f, 8 }, Candidate{ Skull, 10, 1.0f, 2 }));
    CHECK(PreferOver(Candidate{ Cross, 90000, 40.0f, 8 }, Candidate{ TankTarget, 10, 1.0f, 2 }));
}
