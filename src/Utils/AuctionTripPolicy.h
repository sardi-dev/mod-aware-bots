/* Pure auction trip selection rules. */
#ifndef MOD_AWARE_BOTS_AUCTIONTRIPPOLICY_H
#define MOD_AWARE_BOTS_AUCTIONTRIPPOLICY_H
#include <cstdint>
#include <cmath>
#include <vector>
namespace AuctionTripPolicy
{
enum class House { Neutral, Alliance, Horde };
struct Spawn { uint32_t map; float x, y, z; House house; };
inline bool Due(bool visitDue, bool travelled, uint32_t elapsedMs, uint32_t cooldownMinutes)
{
    return visitDue && (!travelled || uint64_t(elapsedMs) >= uint64_t(cooldownMinutes) * 60000);
}
inline int Nearest(std::vector<Spawn> const& spawns, uint32_t map, float x, float y, float z, House house, float maxYards)
{
    if (house == House::Neutral || maxYards < 0) return -1;
    float best = maxYards * maxYards;
    int pick = -1;
    for (size_t i = 0; i < spawns.size(); ++i)
    {
        auto const& s = spawns[i];
        float const dx = s.x-x, dy = s.y-y, dz = s.z-z;
        float const distance = dx*dx + dy*dy + dz*dz;
        if (s.map == map && s.house == house && distance <= best && (pick < 0 || distance < best))
        { best = distance; pick = int(i); }
    }
    return pick;
}
}
#endif
