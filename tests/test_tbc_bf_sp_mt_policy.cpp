#include "TestHarness.h"
#include "../src/strategy/dungeons/TbcOutlandPolicy.h"

TEST(tbc_blood_furnace_nova_retreat)
{
    using namespace TbcOutlandPolicy;
    CHECK(RetreatNova(true, 15.0f));
    CHECK(RetreatNova(true, 2.0f));
    CHECK(!RetreatNova(false, 2.0f));
    CHECK(!RetreatNova(true, NovaSafeDistance));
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
    CHECK(CloseTrio(9.0f, 9.0f, 9.0f));
    CHECK(!CloseTrio(9.0f, 9.0f, 10.0f));
    CHECK(!CloseTrio(10.0f, 9.0f, 9.0f));
    CHECK(SpreadQuagmirran(true, true, true, true));
    CHECK(!SpreadQuagmirran(false, true, true, true));
    CHECK(!SpreadQuagmirran(true, false, true, true));
    CHECK(!SpreadQuagmirran(true, true, false, true));
    CHECK(WoundHealPriority(true, true, true, 99.9f, 20) == 20);
    CHECK(WoundHealPriority(true, true, true, 100, 20) == 0);
    CHECK(WoundHealPriority(true, true, true, 19, 20) == 0);
    CHECK(WoundHealPriority(true, true, true, 20, 20) == 20);
    CHECK(!WoundNeedsHeal(false, true, true, 99));
    CHECK(!WoundNeedsHeal(true, false, true, 99));
    CHECK(!WoundNeedsHeal(true, true, false, 99));
    CHECK(!SpreadQuagmirran(true, true, true, false));
    unsigned const woundedTank = 35 - WoundHealPriority(true, true, true, 35, 20);
    CHECK(PreferHealCandidate(true, false, 19, woundedTank));
    CHECK(!PreferHealCandidate(false, true, woundedTank, 19));
    CHECK(PreferHealCandidate(true, false, 25, 15));
    CHECK(!PreferHealCandidate(false, true, 15, 25));
    CHECK(PreferHealCandidate(false, false, 15, 30));
    CHECK(BlockTargetedAction(true, true));
    CHECK(!BlockTargetedAction(false, true));
    CHECK(!BlockTargetedAction(true, false));
    CHECK(!BlockTargetedAction(false, false));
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

TEST(tbc_mennu_totems_and_broggok_clouds)
{
    using namespace TbcOutlandPolicy;
    CHECK(MennuTotemPriority(18179) > MennuTotemPriority(20208));
    CHECK(MennuTotemPriority(20208) > MennuTotemPriority(18176));
    CHECK(MennuTotemPriority(18176) > MennuTotemPriority(18177));
    CHECK(MennuTotemPriority(18177) > MennuTotemPriority(17941));
    CHECK(FocusMennuTotem(true, false, true, 4, 1));
    CHECK(!FocusMennuTotem(false, false, true, 4, 1));
    CHECK(!FocusMennuTotem(true, true, true, 4, 1));
    CHECK(!FocusMennuTotem(true, false, false, 4, 1));
    CHECK(!FocusMennuTotem(true, false, true, 1, 4));
    CHECK(!FocusMennuTotem(true, false, true, 4, 4));
    CHECK(CloudSafeDistance(0.0f) == 10.0f);
    CHECK(CloudSafeDistance(12.0f) == 14.0f);
    CHECK(LeavePoisonCloud(9.9f, 0.0f));
    CHECK(!LeavePoisonCloud(10.0f, 0.0f));
    CHECK(LeavePoisonCloud(13.0f, 12.0f));
    CHECK(!LeavePoisonCloud(14.0f, 12.0f));
}
