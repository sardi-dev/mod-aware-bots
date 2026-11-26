#include "TestHarness.h"
#include "TravelCalcLink.h"
#include <limits>

TEST(travel_calc_link_arguments)
{
    TravelCalcLink::Arguments a;
    CHECK(TravelCalcLink::Parse("0 4294967295 both", a));
    CHECK(a.from == 0 && a.to == 4294967295u && a.both && !a.test);
    CHECK(TravelCalcLink::Parse(" 12 34 test ", a));
    CHECK(a.test && !a.both);
    CHECK(TravelCalcLink::Parse("12 34", a));
    CHECK(!a.test && !a.both);
    CHECK(!TravelCalcLink::Parse("12 12", a));
    CHECK(!TravelCalcLink::Parse("-1 2", a));
    CHECK(!TravelCalcLink::Parse("4294967296 2", a));
    CHECK(!TravelCalcLink::Parse("999999999999999999999999999 2", a));
    CHECK(!TravelCalcLink::Parse("1 2 both test", a));
    CHECK(!TravelCalcLink::Parse("1 2 other", a));
    CHECK(!TravelCalcLink::Parse("1", a));
}

TEST(travel_calc_link_acceptance)
{
    using TravelCalcLink::Accepted;
    CHECK(Accepted(true, 2, 3.0, 3.0));
    CHECK(!Accepted(false, 2, 0, 0));
    CHECK(Accepted(true, 1, 0, 0));
    CHECK(!Accepted(true, 0, 0, 0));
    CHECK(!Accepted(true, 2, 3.01, 0));
    CHECK(!Accepted(true, 2, 0, 3.01));
    CHECK(!Accepted(true, 2, -1, 0));
    CHECK(!Accepted(true, 2, std::numeric_limits<double>::quiet_NaN(), 0));
}
