/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_PROFESSION_TRAINER_POLICY_H
#define AWARE_BOTS_PROFESSION_TRAINER_POLICY_H

#include "BotProfessionProgress.h"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

// BT-778 (ADR 0016 and 0017): with AiPlayerbot.RandomBotsEarnFirstRanks on, a random bot gets no profession from the free
// trainer sweep. Its factory pair (the "stored pair") is learned the way a player learns it: it walks to a profession
// trainer in town, or to the nearest one on its map, and pays for the first rank with its own money; the existing rank
// training takes over afterwards. These are the pure rules: which skill it wants, when it may go, which trainer.
namespace ProfessionTrainerPolicy
{
// The primary skill the bot still has to learn: the first of its stored pair it does not have, while a primary slot is
// free. 0 when nothing is wanted. A pair entry that is not a primary profession (the factory may store a secondary id or 0)
// is never wanted.
constexpr std::uint32_t WantedSkill(BotProfessionProgress::StoredPair const& pair, bool hasFirst, bool hasSecond,
                                    std::uint32_t freePrimarySlots)
{
    if (!freePrimarySlots)
        return 0;
    if (pair.firstPrimary && pair.first && !hasFirst)
        return pair.first;
    if (pair.secondPrimary && pair.second && !hasSecond)
        return pair.second;
    return 0;
}

// Between two tries the bot waits this long: the first rank costs little, so the wait guards against a trainer it cannot
// reach or cannot pay, not against spending.
constexpr std::uint32_t TRY_GAP_MS = 6 * 60 * 1000;

constexpr std::uint32_t ElapsedMs(std::uint32_t sinceMs, std::uint32_t nowMs) { return nowMs - sinceMs; }

// After a try that found no trainer on the bot's map the next one waits longer: the answer does not change until the bot moves.
constexpr std::uint32_t NO_TRAINER_GAP_MS = 30 * 60 * 1000;

constexpr bool TryDue(bool triedBefore, std::uint32_t lastTryMs, std::uint32_t nowMs, std::uint32_t gapMs = TRY_GAP_MS)
{
    return !triedBefore || ElapsedMs(lastTryMs, nowMs) >= gapMs;
}

// What the first rank costs at the least (copper): every first rank in the data is 10 copper before a reputation discount.
constexpr std::uint64_t FIRST_RANK_COPPER = 10;

// The first rank is paid from the bot's own money, whatever the reserve for repairs, gear and travel says: the owner's rule keeps
// 25 percent of a visit's gold and a reserve for upkeep from the auction house; a bot with 10 copper to its name can still learn
// a trade, and every bot of the reset cohort carries 40 silver or more (2026-12-01).
constexpr bool Affordable(std::uint64_t money) { return money >= FIRST_RANK_COPPER; }

// The walk to a trainer outside the town: only on the bot's own map, within this many yards, and for at most this long
// (the town wandering status ends after 5 minutes anyway; a walk cut short starts again from where the bot stands after
// the next try, so a longer way is walked in legs).
constexpr float FAR_TRAINER_YARDS = 4500.0f;
constexpr std::uint32_t FAR_TRIP_MAX_MS = 15 * 60 * 1000;
// The wandering status of a bot on such a walk lasts this long instead of 5 minutes, so one draw can bring it to the trainer.
constexpr std::uint32_t FAR_STATUS_MS = FAR_TRIP_MAX_MS;
// From here the trainer's grid is loaded around the bot and the town errand finds it (the errand scans 200 yards).
constexpr float FAR_ARRIVE_YARDS = 120.0f;

constexpr bool FarTripMayContinue(std::uint32_t startedMs, std::uint32_t nowMs, bool sameMap)
{
    return sameMap && ElapsedMs(startedMs, nowMs) < FAR_TRIP_MAX_MS;
}

// The status draw (RandomChangeStatus). A bot with a profession of its pair to learn draws the wandering status often and may draw
// it with no NPCs around (the walk to the trainer needs none); a bot with a recipe to craft draws it more often when NPCs are
// around. A weight of 0 or less (the status switched off in the config) stays as it is.
constexpr std::int32_t DRAW_WEIGHT_FIRST_RANK = 60;
constexpr std::int32_t DRAW_WEIGHT_CRAFT = 30;

constexpr std::int32_t WanderNpcWeight(std::int32_t base, bool firstRankNeed, bool craftNeed)
{
    if (base <= 0)
        return base;
    if (firstRankNeed)
        return base > DRAW_WEIGHT_FIRST_RANK ? base : DRAW_WEIGHT_FIRST_RANK;
    if (craftNeed)
        return base > DRAW_WEIGHT_CRAFT ? base : DRAW_WEIGHT_CRAFT;
    return base;
}

constexpr bool WanderNpcAvailable(bool npcsAround, bool firstRankNeed) { return npcsAround || firstRankNeed; }

// The primary skills a trainer spawn can serve, one bit each.
constexpr std::uint32_t SkillBit(std::uint32_t skill)
{
    switch (skill)
    {
        case 164: return 1u << 0;   // Blacksmithing
        case 165: return 1u << 1;   // Leatherworking
        case 171: return 1u << 2;   // Alchemy
        case 182: return 1u << 3;   // Herbalism
        case 186: return 1u << 4;   // Mining
        case 197: return 1u << 5;   // Tailoring
        case 202: return 1u << 6;   // Engineering
        case 333: return 1u << 7;   // Enchanting
        case 393: return 1u << 8;   // Skinning
        case 755: return 1u << 9;   // Jewelcrafting
        case 773: return 1u << 10;  // Inscription
        default: break;
    }
    return 0;
}

struct Spawn
{
    std::uint32_t entry = 0;
    std::uint32_t map = 0;
    float x = 0;
    float y = 0;
    float z = 0;
    std::uint32_t skills = 0;   // SkillBit mask of the profession spells its list teaches
    std::uint32_t faction = 0;  // the trainer's faction template, for the caller's friendliness test
    std::uint32_t minLevel = 0; // the lowest level a first rank it teaches asks for
};

// The nearest spawn on the bot's map that teaches the skill and that the caller finds friendly, within maxYards, or -1.
// Ties go to the lower entry so the choice is stable.
template <class Friendly>
int NearestSpawnByMask(std::vector<Spawn> const& spawns, std::uint32_t map, float x, float y, float z, std::uint32_t mask,
                       float maxYards, Friendly friendly)
{
    std::uint32_t const bit = mask;
    if (!bit)
        return -1;

    int pick = -1;
    float best = maxYards * maxYards;
    for (std::size_t i = 0; i < spawns.size(); ++i)
    {
        Spawn const& s = spawns[i];
        if (s.map != map || !(s.skills & bit) || !friendly(s))
            continue;
        float const dx = s.x - x, dy = s.y - y, dz = s.z - z;
        float const dist = dx * dx + dy * dy + dz * dz;
        if (dist < best || (pick >= 0 && dist == best && s.entry < spawns[std::size_t(pick)].entry))
        {
            best = dist;
            pick = int(i);
        }
    }
    return pick;
}

template <class Friendly>
int NearestSpawn(std::vector<Spawn> const& spawns, std::uint32_t map, float x, float y, float z, std::uint32_t skill,
                 float maxYards, Friendly friendly)
{
    return NearestSpawnByMask(spawns, map, x, y, z, SkillBit(skill), maxYards, friendly);
}

// A town for a recipe that needs a station (a cooking fire, an anvil): the nearest innkeeper on the bot's map. The spawn index
// of the innkeepers marks each with this bit.
constexpr std::uint32_t HUB_BIT = 1u << 31;
// A bot walks to a town for a crafting visit at most this often, and for at most the far trip's time.
constexpr std::uint32_t HUB_TRIP_GAP_MS = 20 * 60 * 1000;
constexpr float HUB_YARDS = 4500.0f;
}  // namespace ProfessionTrainerPolicy

#endif
