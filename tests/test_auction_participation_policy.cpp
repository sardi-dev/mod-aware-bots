#include "AuctionParticipationPolicy.h"
#include "TestHarness.h"
using namespace AuctionParticipationPolicy;

TEST(auction_participation_names_and_share)
{
    auto names = AuctionVisitPolicy::ParseNameList("Alice, Bob");
    CHECK(Participates(names, "ALICE", 1, 1, 0, 10));
    CHECK(!Participates(names, "Other", 1, 90, 100, 10));
    CHECK(!Participates({}, "Other", 1, 90, 0, 10));
    CHECK(Participates({}, "Other", 1, 10, 100, 10));
    CHECK(!Participates({}, "Other", 1, 9, 100, 10));
}

TEST(auction_participation_stable_distribution)
{
    CHECK(Hash(12345) == Hash(12345));
    CHECK(Participates({}, "a", 12345, 10, 37, 10) == Participates({}, "b", 12345, 10, 37, 10));
    unsigned selected = 0;
    for (uint64_t guid = 1; guid <= 10000; ++guid)
        selected += Participates({}, "", guid, 10, 30, 10) ? 1 : 0;
    CHECK(selected >= 2700 && selected <= 3300);
}
