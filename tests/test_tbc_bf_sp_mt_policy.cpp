#include "TestHarness.h"
#include "../src/strategy/dungeons/TbcOutlandPolicy.h"

TEST(tbc_blood_furnace_nova_retreat)
{
    using namespace TbcOutlandPolicy;
    CHECK(RetreatNova(false, true, 15.0f));
    CHECK(!RetreatNova(true, true, 2.0f));
    CHECK(!RetreatNova(false, false, 2.0f));
    CHECK(!RetreatNova(false, true, NovaSafeDistance));
    CHECK(NovaSafeDistance > 15.0f);
    CHECK(AvoidDominatedAlly(true, true));
    CHECK(!AvoidDominatedAlly(false, true));
    CHECK(!AvoidDominatedAlly(true, false));
}

TEST(tbc_slave_pens_positioning)
{
    using namespace TbcOutlandPolicy;
    CHECK(Spread(true, true, true));
    CHECK(!Spread(false, true, true));
    CHECK(!Spread(true, false, true));
    CHECK(!Spread(true, true, false));
    CHECK(SpreadDistance == 10.0f);
    CHECK(WoundHealPriority(true, true, true, 94) == 20);
    CHECK(WoundHealPriority(true, true, true, 95) == 0);
    CHECK(WoundHealPriority(false, true, true, 40) == 0);
    CHECK(WoundHealPriority(true, false, true, 40) == 0);
    CHECK(WoundHealPriority(true, true, false, 40) == 0);
    CHECK(AvoidFrontal(false, true, true));
    CHECK(!AvoidFrontal(true, true, true));
    CHECK(!AvoidFrontal(false, false, true));
    CHECK(!AvoidFrontal(false, true, false));
}

TEST(tbc_mana_tombs_shell_and_beacons)
{
    using namespace TbcOutlandPolicy;
    CHECK(RetreatFrost(true, true, 5.0f, 10.0f));
    CHECK(!RetreatFrost(false, true, 5.0f, 10.0f));
    CHECK(!RetreatFrost(true, false, 5.0f, 10.0f));
    CHECK(!RetreatFrost(true, true, 12.0f, 10.0f));
    CHECK(!RetreatFrost(true, true, 0.0f, 0.0f));
    CHECK(StopShell(true, true));
    CHECK(!StopShell(false, true));
    CHECK(!StopShell(true, false));
    CHECK(FocusBeacon(true, false, true, true));
    CHECK(!FocusBeacon(false, false, true, true));
    CHECK(!FocusBeacon(true, true, true, true));
    CHECK(!FocusBeacon(true, false, false, true));
    CHECK(!FocusBeacon(true, false, true, false));
}
