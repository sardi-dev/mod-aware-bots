/* Pure decisions for auction flights. */
#ifndef MOD_AWARE_BOTS_AUCTIONFLIGHTPOLICY_H
#define MOD_AWARE_BOTS_AUCTIONFLIGHTPOLICY_H
#include "AuctionTripPolicy.h"
namespace AuctionFlightPolicy
{
inline bool Eligible(bool enabled, bool due, bool walkingAvailable, float masterDistance)
{ return enabled && due && !walkingAvailable && masterDistance <= 500.0f && masterDistance >= 0.0f; }
inline int Auctioneer(std::vector<AuctionTripPolicy::Spawn> const& spawns, uint32_t map, float x, float y, float z, AuctionTripPolicy::House house)
{ return AuctionTripPolicy::Nearest(spawns, map, x, y, z, house, 300.0f); }
inline bool HasCapacity(size_t active, uint32_t maximum) { return active < maximum; }
}
#endif
