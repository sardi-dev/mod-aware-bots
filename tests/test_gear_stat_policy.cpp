#include "TestHarness.h"
#include "GearStatPolicy.h"

using namespace GearStatPolicy;

TEST(gear_stat_levels_fall_into_bands_of_ten)
{
    CHECK(BandOf(1) == 0);
    CHECK(BandOf(9) == 0);
    CHECK(BandOf(10) == 1);
    CHECK(BandOf(39) == 3);
    CHECK(BandOf(40) == 4);
    CHECK(BandOf(90) == 9);
    CHECK(BandOf(100) == 9);
    CHECK(BandLabel(0) == "1-9");
    CHECK(BandLabel(3) == "30-39");
    CHECK(BandLabel(9) == "90");
}

TEST(gear_stat_a_band_averages_its_bots)
{
    BandTotals bands[BAND_COUNT];
    BotReading first;
    first.level = 32;
    first.filledSlots = 10;
    first.levelGapSum = 200;   // ten pieces, 20 levels under the bot on average
    first.gapSlots = 6;
    first.completedQuests = 12;
    first.wornItemLevelSum = 110; // ten pieces averaging item level 11
    first.bagFreeSlots = 3;
    first.bagCapacity = 20;
    first.money = 30000;          // 3 gold
    BotReading second;
    second.level = 35;
    second.filledSlots = 12;
    second.levelGapSum = 120;  // twelve pieces, 10 levels under
    second.gapSlots = 2;
    second.completedQuests = 10;
    second.wornItemLevelSum = 144; // twelve pieces averaging item level 12
    second.bagFreeSlots = 5;
    second.bagCapacity = 36;
    second.money = 50000;          // 5 gold
    Add(bands, first);
    Add(bands, second);
    CHECK(bands[3].bots == 2);
    CHECK(bands[4].bots == 0);
    CHECK(FormatBand(3, bands[3]) ==
          "band=30-39 bots=2 filledSlots=11.00 avgLevelGap=14.55 gapSlots=4.00 completedQuests=11.00 avgIlvl=11.55 "
          "bagFree=4.00 bagCap=28.00 goldMed=5.00");
}

TEST(gear_stat_an_empty_band_prints_zeros_without_dividing_by_zero)
{
    BandTotals empty;
    CHECK(FormatBand(5, empty) ==
          "band=50-59 bots=0 filledSlots=0.00 avgLevelGap=0.00 gapSlots=0.00 completedQuests=0.00 avgIlvl=0.00 bagFree=0.00 "
          "bagCap=0.00 goldMed=0.00");
}

TEST(gear_stat_median_gold_is_the_middle_bot)
{
    BandTotals bands[BAND_COUNT];
    for (uint64_t money : { uint64_t(10000), uint64_t(90000), uint64_t(30000) })
    {
        BotReading reading;
        reading.level = 32;
        reading.money = money;
        Add(bands, reading);
    }
    CHECK(MedianMoney(bands[3]) == 30000);
    CHECK(FormatBand(3, bands[3]).find("goldMed=3.00") != std::string::npos);
}

TEST(gear_stat_event_fields_print_the_change_since_the_last_line)
{
    std::vector<Field> fields = { { "listed", 7 }, { "bought", 2 }, { "held", 0 } };
    CHECK(FormatFields(fields, {}) == "listed=7 bought=2 held=0");
    std::vector<uint64_t> const last = Values(fields);
    fields[0].value = 10;
    fields[1].value = 2;
    fields[2].value = 4;
    CHECK(FormatFields(fields, last) == "listed=3 bought=0 held=4");
    // A counter the old line did not have counts from zero; one that fell prints 0.
    CHECK(FormatFields(fields, { 11 }) == "listed=0 bought=2 held=4");
}

TEST(gear_stat_is_due_after_the_minutes_and_never_with_zero)
{
    CHECK(!Due(29 * 60 * 1000 + 999, 30));
    CHECK(Due(30 * 60 * 1000, 30));
    CHECK(!Due(10 * 60 * 60 * 1000, 0));
}
