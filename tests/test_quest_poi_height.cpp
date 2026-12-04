#include "TestHarness.h"
#include "QuestPoiHeight.h"

// BT-926: the height of a quest POI, with the Gilneas City reads of build 80.

TEST(quest_poi_height_no_terrain_read_means_no_poi_even_with_the_default_water_level)
{
    // (-1790,1427) in Gilneas City: the terrain read finds nothing, the grid has no liquid and answers -500.
    float z = 1.0f;
    CHECK(!QuestPoiHeight::Surface(-100000.0f, -500.0f, z));
    CHECK(!QuestPoiHeight::Surface(-200000.0f, -500.0f, z));
    CHECK(z == 1.0f);
}

TEST(quest_poi_height_takes_the_higher_of_terrain_and_water)
{
    float z = 0.0f;
    // (-1438,1401) in Gilneas City: ground at 35.6, no liquid.
    CHECK(QuestPoiHeight::Surface(35.6f, -500.0f, z));
    CHECK(z == 35.6f);
    // A lake: the surface is the water level above the bed.
    CHECK(QuestPoiHeight::Surface(-12.0f, 0.5f, z));
    CHECK(z == 0.5f);
}
