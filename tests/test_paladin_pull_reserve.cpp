#include "TestHarness.h"
#include "PullBouncePolicy.h"
#include "TauntTargetPolicy.h"

TEST(paladin_pull_reserves_taunt_when_a_damaging_pull_is_ready)
{
    using namespace PullBouncePolicy;
    CHECK(ChoosePaladinPull(true, true, true) == PaladinPull::Shield);
    CHECK(ChoosePaladinPull(false, true, true) == PaladinPull::Judgment);
    CHECK(ChoosePaladinPull(false, false, true) == PaladinPull::Taunt);
    CHECK(ChoosePaladinPull(false, false, false) == PaladinPull::Judgment);
}

TEST(taunt_requires_a_creature_with_a_victim_and_lost_aggro)
{
    using TauntTargetPolicy::LostAggro;
    CHECK(!LostAggro(false, false, false, false, false));
    CHECK(!LostAggro(true, true, true, false, false));
    CHECK(!LostAggro(true, false, false, false, false));
    CHECK(!LostAggro(true, false, true, true, false));
    CHECK(!LostAggro(true, false, true, false, true));
    CHECK(LostAggro(true, false, true, false, false));
}
