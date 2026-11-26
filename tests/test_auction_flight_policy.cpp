#include "AuctionFlightPolicy.h"
#include "TestHarness.h"
using namespace AuctionFlightPolicy;
using namespace AuctionTripPolicy;

TEST(auction_flight_eligibility)
{
    CHECK(Eligible(true, true, false, 500));
    CHECK(!Eligible(false, true, false, 10));
    CHECK(!Eligible(true, false, false, 10));
    CHECK(!Eligible(true, true, true, 10));
    CHECK(!Eligible(true, true, false, 501));
    CHECK(!Eligible(true, true, false, -1));
}
TEST(auction_flight_destination_and_cap)
{
    std::vector<Spawn> spawns = {{1, 300, 0, 0, House::Alliance}, {1, 1, 0, 0, House::Horde},
                                  {2, 1, 0, 0, House::Alliance}};
    CHECK(Auctioneer(spawns, 1, 0, 0, 0, House::Alliance) == 0);
    CHECK(Auctioneer(spawns, 1, -1, 0, 0, House::Alliance) == -1);
    CHECK(Auctioneer(spawns, 1, 0, 0, 0, House::Horde) == 1);
    CHECK(Auctioneer(spawns, 2, 0, 0, 0, House::Alliance) == 2);
    CHECK(HasCapacity(2, 3));
    CHECK(!HasCapacity(3, 3));
    CHECK(!HasCapacity(0, 0));
}
