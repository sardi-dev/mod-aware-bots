/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_FAST_WALK_BUDGET_H
#define AWARE_BOTS_FAST_WALK_BUDGET_H

#include <cstddef>
#include <cstdint>
#include <map>

// BT-813: a bot on a far walk to a profession trainer or a town acts in every rotation slot instead of one in ten, so
// the walk takes minutes rather than an hour. Such a bot costs about ten times the AI work of a resting one, and after
// a reset hundreds of bots may want the walk at once, so only CAP bots get the full pace at a time; the others walk at
// the normal pace until a place frees up. A place is held until its walk ends or HOLD_MS passes (the walk lasts at most
// 15 minutes). Pure and not thread safe: the caller holds a lock.
namespace FastWalkBudget
{
constexpr size_t CAP = 20;
constexpr uint32_t HOLD_MS = 20 * 60 * 1000;

inline uint32_t ElapsedMs(uint32_t since, uint32_t now) { return now - since; }

class Budget
{
public:
    // True when the bot may walk at the full pace now: it holds a place, or a place is free and it takes it.
    bool Claim(uint64_t guid, uint32_t now)
    {
        Expire(now);
        auto const found = places.find(guid);
        if (found != places.end())
            return true;
        if (places.size() >= CAP)
            return false;
        places[guid] = now;
        return true;
    }

    // The walk ended (arrived, gave up, status changed): the place is free for the next bot.
    void Release(uint64_t guid) { places.erase(guid); }

    size_t Held() const { return places.size(); }

private:
    void Expire(uint32_t now)
    {
        for (auto it = places.begin(); it != places.end();)
        {
            if (ElapsedMs(it->second, now) >= HOLD_MS)
                it = places.erase(it);
            else
                ++it;
        }
    }

    std::map<uint64_t, uint32_t> places;
};
}  // namespace FastWalkBudget

#endif
