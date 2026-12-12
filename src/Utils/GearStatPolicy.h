/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_STAT_POLICY_H
#define AWARE_BOTS_GEAR_STAT_POLICY_H

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

// The "[GEARSTAT]" summary of the gear audit of 2026-12-06 (Manager/GearStat.cpp): every AiPlayerbot.GearStat.Minutes the
// world thread reads the online random bots by level band of 10 and prints how well they are dressed, and what the gear
// sources did since the last line. Pure formatting and arithmetic here, so the numbers are tested.
namespace GearStatPolicy
{
// Bands of ten levels: 0 is levels 1 to 9, 1 is 10 to 19, and so on; 9 holds 90.
constexpr uint32_t BAND_COUNT = 10;

constexpr uint32_t BandOf(uint32_t level)
{
    uint32_t const band = level / 10;
    return band < BAND_COUNT ? band : BAND_COUNT - 1;
}

inline std::string BandLabel(uint32_t band)
{
    if (band == 0)
        return "1-9";
    if (band >= BAND_COUNT - 1)
        return "90";
    return std::to_string(band * 10) + "-" + std::to_string(band * 10 + 9);
}

// What one bot adds to its band.
struct BotReading
{
    uint32_t level = 0;
    uint32_t filledSlots = 0;      // of the 16 audit slots (no shirt, no tabard)
    int64_t levelGapSum = 0;       // over the worn pieces: bot level minus required level
    uint32_t gapSlots = 0;         // empty or very poor audit slots
    uint32_t completedQuests = 0;  // quests complete in the log, not handed in
    uint64_t wornItemLevelSum = 0; // over the filled slots: the pieces' item levels
    uint32_t bagCapacity = 0;      // backpack plus equipped bags
    uint32_t bagFreeSlots = 0;     // empty bag slots
    uint64_t money = 0;            // copper carried (the band median comes from all readings)
};

struct BandTotals
{
    uint32_t bots = 0;
    uint64_t filledSlots = 0;
    int64_t levelGapSum = 0;
    uint64_t gapSlots = 0;
    uint64_t completedQuests = 0;
    uint64_t wornItemLevelSum = 0;
    uint64_t bagCapacity = 0;
    uint64_t bagFreeSlots = 0;
    std::vector<uint64_t> moneyValues; // one per bot, for the median gold
};

inline void Add(BandTotals bands[BAND_COUNT], BotReading const& bot)
{
    BandTotals& band = bands[BandOf(bot.level)];
    ++band.bots;
    band.filledSlots += bot.filledSlots;
    band.levelGapSum += bot.levelGapSum;
    band.gapSlots += bot.gapSlots;
    band.completedQuests += bot.completedQuests;
    band.wornItemLevelSum += bot.wornItemLevelSum;
    band.bagCapacity += bot.bagCapacity;
    band.bagFreeSlots += bot.bagFreeSlots;
    band.moneyValues.push_back(bot.money);
}

// The middle carried money of the band in copper (the taller of the two middle values for an even count).
inline uint64_t MedianMoney(BandTotals const& band)
{
    if (band.moneyValues.empty())
        return 0;

    std::vector<uint64_t> values = band.moneyValues;
    std::nth_element(values.begin(), values.begin() + values.size() / 2, values.end());
    return values[values.size() / 2];
}

inline double Average(uint64_t sum, uint64_t count)
{
    return count ? double(sum) / double(count) : 0.0;
}

// "band=30-39 bots=125 filledSlots=10.60 avgLevelGap=21.40 gapSlots=5.40 completedQuests=11.20 avgIlvl=24.10
// bagFree=3.40 bagCap=28.00 goldMed=12.34": filledSlots, gapSlots, completedQuests, bagFree and bagCap are averages per
// bot; avgLevelGap and avgIlvl are averages over all worn pieces of the band (bot level minus the piece's required
// level, and the piece's item level); goldMed is the median carried gold.
inline std::string FormatBand(uint32_t band, BandTotals const& totals)
{
    char text[384];
    double const gap = totals.filledSlots ? double(totals.levelGapSum) / double(totals.filledSlots) : 0.0;
    double const avgIlvl = totals.filledSlots ? double(totals.wornItemLevelSum) / double(totals.filledSlots) : 0.0;
    std::snprintf(text, sizeof(text),
                  "band=%s bots=%u filledSlots=%.2f avgLevelGap=%.2f gapSlots=%.2f completedQuests=%.2f avgIlvl=%.2f bagFree=%.2f bagCap=%.2f goldMed=%.2f",
                  BandLabel(band).c_str(), totals.bots, Average(totals.filledSlots, totals.bots), gap,
                  Average(totals.gapSlots, totals.bots), Average(totals.completedQuests, totals.bots), avgIlvl,
                  Average(totals.bagFreeSlots, totals.bots), Average(totals.bagCapacity, totals.bots),
                  double(MedianMoney(totals)) / 10000.0);
    return text;
}

// One counter of the event line.
struct Field
{
    char const* name = "";
    uint64_t value = 0;
};

// "name=12 other=0": the change since `last` (the values of the previous line, same order), or the values as they are
// when `last` is empty. A counter that fell (never happens, the counters only grow) prints 0.
inline std::string FormatFields(std::vector<Field> const& fields, std::vector<uint64_t> const& last)
{
    std::string text;
    for (size_t i = 0; i < fields.size(); ++i)
    {
        uint64_t const before = i < last.size() ? last[i] : 0;
        uint64_t const change = fields[i].value >= before ? fields[i].value - before : 0;
        if (!text.empty())
            text += ' ';
        text += fields[i].name;
        text += '=';
        text += std::to_string(change);
    }
    return text;
}

inline std::vector<uint64_t> Values(std::vector<Field> const& fields)
{
    std::vector<uint64_t> values;
    values.reserve(fields.size());
    for (Field const& field : fields)
        values.push_back(field.value);
    return values;
}

// The summary is due when `minutes` have passed since the last line; 0 minutes switches it off.
constexpr bool Due(uint32_t sinceLastMs, uint32_t minutes)
{
    return minutes && sinceLastMs >= minutes * 60u * 1000u;
}
}  // namespace GearStatPolicy

#endif
