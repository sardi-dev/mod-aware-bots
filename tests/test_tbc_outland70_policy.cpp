#include "TestHarness.h"
#include "../src/strategy/dungeons/TbcOutland70Policy.h"

TEST(tbc_outland70_adds)
{
    using namespace TbcOutland70Policy;
    CHECK(BossForAdd(17621) == 16808);
    CHECK(BossForAdd(17951) == 17796);
    CHECK(BossForAdd(17954) == 17798);
    CHECK(BossForAdd(19953) == 17975);
    CHECK(BossForAdd(19949) == 17977);
    CHECK(BossForAdd(20083) == 17976);
    CHECK(BossForAdd(21466) == 20912);
    CHECK(BossForAdd(21467) == 20912);
    CHECK(!BossForAdd(1));
    CHECK(!EligibleAdd(17954, false, true));
    CHECK(EligibleAdd(17954, true, true));
    CHECK(!EligibleAdd(17954, true, false));
    CHECK(EligibleAdd(19949, false, true));
    CHECK(FocusAdd(true, false, true, true, false));
    CHECK(!FocusAdd(true, true, true, true, false));
    CHECK(!FocusAdd(false, false, true, true, false));
    CHECK(!FocusAdd(true, false, false, true, false));
    CHECK(!FocusAdd(true, false, true, false, false));
    CHECK(!FocusAdd(true, false, true, true, true));
}
TEST(tbc_outland70_movement_and_protection)
{
    using namespace TbcOutland70Policy;
    CHECK(Spread(true, false, true));
    CHECK(!Spread(false, false, true));
    CHECK(!Spread(true, true, true));
    CHECK(!Spread(true, false, false));
    CHECK(Retreat(true, true, 9.0f, 10.0f));
    CHECK(!Retreat(false, true, 1.0f, 10.0f));
    CHECK(!Retreat(true, false, 1.0f, 10.0f));
    CHECK(!Retreat(true, true, 10.0f, 10.0f));
    CHECK(ProtectMedivh(269, 15608));
    CHECK(!ProtectMedivh(269, 1));
    CHECK(!ProtectMedivh(1, 15608));
    CHECK(BlockHarm(true, true));
    CHECK(!BlockHarm(true, false));
    CHECK(!BlockHarm(false, true));
    CHECK(EscortThreat(true, false, 30.0f));
    CHECK(EscortThreat(false, true, 30.0f));
    CHECK(!EscortThreat(false, false, 15.0f));
    CHECK(EscortThreat(false, false, 14.9f));
    CHECK(InterruptMindRend(true));
    CHECK(!InterruptMindRend(false));
}
