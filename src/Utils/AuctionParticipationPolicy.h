/* Stable auction participant selection, independent of server state. */
#ifndef MOD_AWARE_BOTS_AUCTIONPARTICIPATIONPOLICY_H
#define MOD_AWARE_BOTS_AUCTIONPARTICIPATIONPOLICY_H
#include "AuctionVisitPolicy.h"
#include <cstdint>

namespace AuctionParticipationPolicy
{
inline uint64_t Hash(uint64_t guid)
{
    guid += 0x9e3779b97f4a7c15ULL;
    guid = (guid ^ (guid >> 30)) * 0xbf58476d1ce4e5b9ULL;
    guid = (guid ^ (guid >> 27)) * 0x94d049bb133111ebULL;
    return guid ^ (guid >> 31);
}

inline bool Participates(std::vector<std::string> const& names, std::string const& name, uint64_t guid,
                         uint32_t level, uint32_t percent, uint32_t minLevel)
{
    if (!names.empty())
        return AuctionVisitPolicy::NameAllowed(names, name);
    return level >= minLevel && Hash(guid) % 100 < percent;
}
}
#endif
