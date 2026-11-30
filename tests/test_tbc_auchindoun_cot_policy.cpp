#include "TestHarness.h"
#include "../src/strategy/dungeons/TbcAuchindounCotPolicy.h"

TEST(tbc_shadow_labyrinth_targeting)
{
    using namespace TbcAuchindounCotPolicy;
    CHECK(FocusTraveler(true, false, true, true, true));
    CHECK(!FocusTraveler(false, false, true, true, true));
    CHECK(!FocusTraveler(true, true, true, true, true));
    CHECK(!FocusTraveler(true, false, false, true, true));
    CHECK(!FocusTraveler(true, false, true, false, true));
    CHECK(!FocusTraveler(true, false, true, true, false));
    CHECK(ProtectTarget(false, true, true));
    CHECK(!ProtectTarget(false, false, true));
    CHECK(!ProtectTarget(false, true, false));
    CHECK(BlockHarm(true, true));
    CHECK(!BlockHarm(true, false));
    CHECK(!BlockHarm(false, true));
    CHECK(Retreat(true, true, 34.0f, 36.0f));
    CHECK(!Retreat(false, true, 1.0f, 36.0f));
    CHECK(!Retreat(true, true, 36.0f, 36.0f));
    CHECK(Retreat(true, true, 11.0f, 12.0f));
    CHECK(!Retreat(false, true, 1.0f, 12.0f));
    CHECK(!Retreat(true, true, 12.0f, 12.0f));
}
TEST(tbc_old_hillsbrad_mechanics)
{
    using namespace TbcAuchindounCotPolicy;
    CHECK(ProtectTarget(true, false, false));
    CHECK(Retreat(true, true, 9.0f, 10.0f));
    CHECK(!Retreat(false, true, 1.0f, 10.0f));
    CHECK(!Retreat(true, false, 1.0f, 10.0f));
    CHECK(!Retreat(true, true, 10.0f, 10.0f));
    CHECK(AvoidBreath(true, false, true));
    CHECK(!AvoidBreath(false, false, true));
    CHECK(!AvoidBreath(true, true, true));
    CHECK(!AvoidBreath(true, false, false));
    CHECK(InterruptHeal(true));
    CHECK(!InterruptHeal(false));
    CHECK(AssistEscort(true, true, false));
    CHECK(!AssistEscort(false, true, false));
    CHECK(!AssistEscort(true, false, false));
    CHECK(!AssistEscort(true, true, true));
}
