/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#ifndef PLAYERBOTS_INTERRUPT_OCCURRENCE_CACHE_H
#define PLAYERBOTS_INTERRUPT_OCCURRENCE_CACHE_H

#include <array>
#include <cstddef>
#include <cstdint>

namespace SkillMistakePolicy
{
// ADR 0037 phase 2: the interrupt trigger and the interrupt action of a bot observe one cast at different times, so a
// decision per gate disagreed. Both ask this per-bot cache, which hands out one occurrence number per cast: caster, spell
// and the cast's own identity (a new cast of the same spell is a new occurrence, so a miss is never repeated on every
// cast). Entries end with the cast, expire after EXPIRY_MS unseen, and the cache is small and per bot.
class InterruptOccurrenceCache
{
public:
    static constexpr std::uint32_t EXPIRY_MS = 10000;
    // A new Spell often reuses the freed one's address, so a cast not seen for this long is a new cast as well (the bots
    // look at a cast every few hundred milliseconds while it runs; the group interrupt gate forgets after 1.5 s too).
    static constexpr std::uint32_t NEW_CAST_GAP_MS = 1500;
    static constexpr std::size_t CAPACITY = 8;

    explicit InterruptOccurrenceCache(std::uint64_t seed = 0) : sequence(seed) {}

    // Zero means the cache is full, so the caller can leave the interrupt alone.
    std::uint64_t Observe(std::uint64_t caster, std::uint32_t spell, std::uint32_t now, std::uint64_t castId = 0)
    {
        Entry* free = nullptr;
        for (Entry& entry : entries)
        {
            if (entry.occurrence && now - entry.lastSeen >= EXPIRY_MS)
                entry = {};
            if (entry.occurrence && entry.caster == caster && entry.spell == spell)
            {
                if (entry.castId != castId || now - entry.lastSeen > NEW_CAST_GAP_MS)
                {
                    if (++sequence == 0)
                        ++sequence;
                    entry.castId = castId;
                    entry.occurrence = sequence;
                }
                entry.lastSeen = now;
                return entry.occurrence;
            }
            if (!entry.occurrence && !free)
                free = &entry;
        }
        if (!free)
            return 0;
        if (++sequence == 0)
            ++sequence;
        *free = { caster, spell, now, sequence, castId };
        return sequence;
    }

    void End(std::uint64_t caster, std::uint32_t spell)
    {
        for (Entry& entry : entries)
            if (entry.occurrence && entry.caster == caster && entry.spell == spell)
                entry = {};
    }

    void Clear()
    {
        entries = {};
    }

private:
    struct Entry
    {
        std::uint64_t caster = 0;
        std::uint32_t spell = 0;
        std::uint32_t lastSeen = 0;
        std::uint64_t occurrence = 0;
        std::uint64_t castId = 0;
    };
    std::array<Entry, CAPACITY> entries{};
    std::uint64_t sequence;
};
} // namespace SkillMistakePolicy
#endif
