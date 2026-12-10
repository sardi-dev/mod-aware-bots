/* This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE). */
#ifndef AWARE_BOTS_DEATH_GUARD_POLICY_H
#define AWARE_BOTS_DEATH_GUARD_POLICY_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace DeathGuardPolicy
{
constexpr uint32_t SICKNESS_SPELL = 15007;
constexpr std::size_t HISTORY_CAPACITY = 16;

constexpr bool SicknessErrands(bool enabled, bool randomBot, bool hasAura)
{
    return enabled && randomBot && hasAura;
}

struct Death
{
    uint64_t time = 0;
    uint32_t zone = 0;
    uint32_t quest = 0;
};

struct History
{
    std::array<Death, HISTORY_CAPACITY> entries{};
    std::size_t next = 0;
    std::size_t count = 0;
};

inline void Append(History& history, Death death)
{
    history.entries[history.next] = death;
    history.next = (history.next + 1) % HISTORY_CAPACITY;
    if (history.count < HISTORY_CAPACITY)
        ++history.count;
}

// Report the most recent qualifying zone and the latest recorded quest there.
inline bool FindLoop(History const& history, uint64_t now, uint32_t deaths, uint32_t minutes, Death& result)
{
    if (!deaths || deaths > HISTORY_CAPACITY || !minutes)
        return false;
    uint64_t const window = uint64_t(minutes) * 60;
    for (std::size_t i = 0; i < history.count; ++i)
    {
        Death const& latest = history.entries[(history.next + HISTORY_CAPACITY - 1 - i) % HISTORY_CAPACITY];
        if (!latest.zone || latest.time > now || now - latest.time > window)
            continue;
        uint32_t count = 0;
        for (std::size_t j = 0; j < history.count; ++j)
        {
            Death const& entry = history.entries[(history.next + HISTORY_CAPACITY - 1 - j) % HISTORY_CAPACITY];
            if (entry.zone == latest.zone && entry.time <= now && now - entry.time <= window)
                ++count;
        }
        if (count >= deaths)
        {
            result = latest;
            return true;
        }
    }
    return false;
}

inline bool Avoided(uint32_t zone, uint32_t avoidedZone, uint64_t until, uint64_t now)
{
    return zone && zone == avoidedZone && now < until;
}
}
#endif
