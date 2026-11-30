#include "TestHarness.h"
#include "FightSafetyPolicy.h"

TEST(hunter_pet_taunt_follows_living_group_tank)
{
    CHECK(FightSafetyPolicy::IsLivingOtherTank(true, true, false));
    CHECK(!FightSafetyPolicy::IsLivingOtherTank(true, false, false));
    CHECK(!FightSafetyPolicy::IsLivingOtherTank(true, true, true));
    CHECK(!FightSafetyPolicy::IsLivingOtherTank(false, true, false));
    CHECK(!FightSafetyPolicy::PetTauntEnabled(true));
    CHECK(FightSafetyPolicy::PetTauntEnabled(false));
}

TEST(spread_requires_engagement_and_a_fight_anchor)
{
    CHECK(FightSafetyPolicy::NearFight(0.0f));
    CHECK(FightSafetyPolicy::NearFight(30.0f));
    CHECK(!FightSafetyPolicy::NearFight(30.01f));
    CHECK(!FightSafetyPolicy::NearFight(-1.0f));
    CHECK(FightSafetyPolicy::SpreadTargetAllowed(true, true, false));
    CHECK(FightSafetyPolicy::SpreadTargetAllowed(true, false, true));
    CHECK(!FightSafetyPolicy::SpreadTargetAllowed(true, false, false));
    CHECK(!FightSafetyPolicy::SpreadTargetAllowed(false, true, true));
    CHECK(!FightSafetyPolicy::SpreadTargetAllowed(false, false, false));
}
