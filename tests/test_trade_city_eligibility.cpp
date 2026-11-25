#include "TestHarness.h"
#include "TradeChannelPolicy.h"

TEST(trade_city_requires_city_channel_and_core_zone_eligibility)
{
    CHECK(TradeChannelPolicy::CityEligible(true, true));
    CHECK(!TradeChannelPolicy::CityEligible(false, true));
    CHECK(!TradeChannelPolicy::CityEligible(true, false));
    CHECK(!TradeChannelPolicy::CityEligible(false, false));
}
