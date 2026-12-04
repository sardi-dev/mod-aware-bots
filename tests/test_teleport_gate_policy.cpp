#include "TestHarness.h"
#include "TeleportGatePolicy.h"

using namespace TeleportGatePolicy;

TEST(teleport_gate_a_raid_meets_the_instance_gates)
{
    CHECK(HasInstanceGates(MAP_TYPE_RAID));      // Terrace of Endless Spring (996): the reason used to stop at not-an-instance-gate
    CHECK(HasInstanceGates(MAP_TYPE_DUNGEON));
    CHECK(HasInstanceGates(MAP_TYPE_SCENARIO));
}

TEST(teleport_gate_open_world_and_pvp_maps_have_no_instance_gates)
{
    CHECK(!HasInstanceGates(MAP_TYPE_COMMON));
    CHECK(!HasInstanceGates(MAP_TYPE_BATTLEGROUND));
    CHECK(!HasInstanceGates(MAP_TYPE_ARENA));
}

TEST(teleport_gate_dungeons_and_raids_take_the_group_difficulty)
{
    CHECK(TakesGroupDifficulty(MAP_TYPE_DUNGEON));
    CHECK(TakesGroupDifficulty(MAP_TYPE_RAID));
    CHECK(!TakesGroupDifficulty(MAP_TYPE_SCENARIO));
    CHECK(!TakesGroupDifficulty(MAP_TYPE_COMMON));
    CHECK(!TakesGroupDifficulty(MAP_TYPE_BATTLEGROUND));
}
