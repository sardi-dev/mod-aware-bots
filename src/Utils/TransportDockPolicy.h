/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef _PLAYERBOT_TRANSPORTDOCKPOLICY_H
#define _PLAYERBOT_TRANSPORTDOCKPOLICY_H

// Pure decisions for roam trips that board a boat, zeppelin or elevator (BT-788). No game types, so tests/ builds it.

#include <cstdint>
#include <unordered_map>

namespace TransportDockPolicy
{
// A dock wait on a transport that was never found gives up after this long. Every transport the core spawns exists
// from boot, so a bot standing at its dock that cannot find it will not find it later (BT-788: 89 waits of 12 minutes
// for the Rut'theran boat, which has no `transports` row on 5.4.8).
constexpr uint32_t kMissingGiveUpMs = 60 * 1000;

// This many dock-wait timeouts at one transport inside kFailureWindowMs block routes that use it for kBlockMs.
constexpr uint32_t kTimeoutsToBlock = 3;
constexpr uint32_t kFailureWindowMs = 6 * 60 * 60 * 1000;
constexpr uint32_t kBlockMs = 2 * 60 * 60 * 1000;

// Does a transport run on this core? A moving one (boat, zeppelin: MO transport) on a continent only runs when the
// `transports` table spawns it; instance transports are made by scripts, and static platforms (elevators) are
// ordinary gameobject spawns.
inline bool RunsOnThisCore(bool movingTransport, bool instanceMap, bool hasTransportsRow)
{
    return !movingTransport || instanceMap || hasTransportsRow;
}

inline bool GiveUpOnMissing(bool lastReasonNotFound, uint32_t waitedMs)
{
    return lastReasonNotFound && waitedMs >= kMissingGiveUpMs;
}

// Dock-wait timeouts per transport entry. Times are getMSTime() values: differences use unsigned wrap-around.
class DockFailureMemory
{
public:
    void RecordTimeout(uint32_t entry, uint32_t nowMs)
    {
        Entry& e = m_entries[entry];
        if (!e.count || uint32_t(nowMs - e.firstMs) > kFailureWindowMs)
        {
            e.count = 0;
            e.firstMs = nowMs;
        }
        if (++e.count >= kTimeoutsToBlock)
            Block(e, nowMs);
    }

    // A transport that is not there at all is blocked at once.
    void RecordMissing(uint32_t entry, uint32_t nowMs) { Block(m_entries[entry], nowMs); }

    bool Blocked(uint32_t entry, uint32_t nowMs) const
    {
        auto const it = m_entries.find(entry);
        return it != m_entries.end() && it->second.blockedAtMs && uint32_t(nowMs - it->second.blockedAtMs) < kBlockMs;
    }

private:
    struct Entry
    {
        uint32_t count = 0;
        uint32_t firstMs = 0;
        uint32_t blockedAtMs = 0;  // 0: never blocked
    };

    static void Block(Entry& e, uint32_t nowMs) { e.blockedAtMs = nowMs ? nowMs : 1; }

    std::unordered_map<uint32_t, Entry> m_entries;
};
}  // namespace TransportDockPolicy

#endif
