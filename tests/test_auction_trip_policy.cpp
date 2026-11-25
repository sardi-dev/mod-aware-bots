#include "AuctionTripPolicy.h"
#include "TestHarness.h"
using namespace AuctionTripPolicy;

TEST(auction_trip_due_and_cooldown)
{
    CHECK(!Due(false, false, 0, 90));
    CHECK(Due(true, false, 0, 90));
    CHECK(!Due(true, true, 5399999, 90));
    CHECK(Due(true, true, 5400000, 90));
    CHECK(Due(true, true, 0, 0));
    CHECK(!Due(true, true, 0xffffffffu, 100000));
}
TEST(auction_trip_nearest_own_house_on_map_within_range)
{
    std::vector<Spawn> s = {{1, 3, 4, 0, House::Alliance}, {1, 1, 0, 0, House::Horde},
                            {2, 1, 0, 0, House::Alliance}, {1, 0, 0, 6, House::Alliance}};
    CHECK(Nearest(s, 1, 0, 0, 0, House::Alliance, 5) == 0);
    CHECK(Nearest(s, 1, 0, 0, 0, House::Alliance, 4) == -1);
    CHECK(Nearest(s, 1, 0, 0, 0, House::Horde, 5) == 1);
    CHECK(Nearest(s, 2, 0, 0, 0, House::Alliance, 5) == 2);
    CHECK(Nearest(s, 1, 0, 0, 0, House::Neutral, 10) == -1);
    CHECK(Nearest({}, 1, 0, 0, 0, House::Alliance, 5) == -1);
}
