#include "TestHarness.h"
#include "GearAuctionPolicy.h"

using namespace GearAuctionPolicy;

namespace
{
// A green BoE piece a bot cannot use: vendor price 1 gold, listable from 1 gold 25 silver to 3 gold (the 5 percent cut and
// the 15 percent deposit still leave a gain over the vendor from 1 gold 21 silver on).
Facts Piece()
{
    Facts facts;
    facts.enabled = true;
    facts.participates = true;
    facts.gear = true;
    facts.tradable = true;
    facts.someClassCanUse = true;
    facts.hasRange = true;
    facts.quality = 2;
    facts.vendorSellPrice = 10000;
    facts.range.minCopper = 12500;
    facts.range.maxCopper = 30000;
    facts.range.priceClass = PricePolicy::PriceClass::WorldNormal;
    return facts;
}
}  // namespace

TEST(gear_auction_a_green_boe_piece_with_a_good_range_is_held)
{
    CHECK(Hold(Piece()));
    CHECK(Judge(Piece()) == Verdict::Hold);
}

TEST(gear_auction_switch_and_participation_decide_first)
{
    Facts facts = Piece();
    facts.enabled = false;
    CHECK(Judge(facts) == Verdict::Off);
    facts = Piece();
    facts.participates = false;
    CHECK(Judge(facts) == Verdict::NotParticipant);
}

TEST(gear_auction_soulbound_and_bind_on_pickup_pieces_go_to_the_vendor)
{
    Facts facts = Piece();
    facts.tradable = false;
    CHECK(Judge(facts) == Verdict::NotTradable);
    CHECK(!Hold(facts));
}

TEST(gear_auction_greys_and_whites_go_to_the_vendor)
{
    Facts facts = Piece();
    facts.quality = 1;
    CHECK(Judge(facts) == Verdict::LowQuality);
    facts.quality = 0;
    CHECK(!Hold(facts));
    facts.quality = 3;
    CHECK(Hold(facts));
}

TEST(gear_auction_a_range_under_the_vendor_price_plus_ten_percent_is_not_held)
{
    Facts facts = Piece();
    facts.range.minCopper = 10900;
    CHECK(Judge(facts) == Verdict::BelowVendor);
    // 11,000 is exactly the floor, but the deposit and the cut still have to leave a gain.
    facts.range.minCopper = 11000;
    CHECK(Judge(facts) == Verdict::BelowVendor);
    facts.range.minCopper = 12100;
    CHECK(Judge(facts) == Verdict::BelowVendor);
    facts.range.minCopper = 12500;
    CHECK(Judge(facts) == Verdict::Hold);
}

TEST(gear_auction_no_range_or_no_class_to_use_it_goes_to_the_vendor)
{
    Facts facts = Piece();
    facts.hasRange = false;
    CHECK(Judge(facts) == Verdict::NoRange);
    facts = Piece();
    facts.someClassCanUse = false;
    CHECK(Judge(facts) == Verdict::NotGear);
    facts = Piece();
    facts.gear = false;
    CHECK(Judge(facts) == Verdict::NotGear);
}

TEST(gear_auction_never_clogs_the_bags)
{
    Facts facts = Piece();
    facts.bagPercent = 70;
    CHECK(Judge(facts) == Verdict::BagsFull);
    facts.bagPercent = 69;
    CHECK(Hold(facts));
    facts.heldBefore = MAX_HELD_STACKS;
    CHECK(Judge(facts) == Verdict::TooMany);
    facts.heldBefore = MAX_HELD_STACKS - 1;
    CHECK(Hold(facts));
}

TEST(gear_auction_a_piece_is_held_for_two_days_at_most)
{
    Facts facts = Piece();
    facts.heldSeconds = MAX_HOLD_SECONDS - 1;
    CHECK(Hold(facts));
    facts.heldSeconds = MAX_HOLD_SECONDS;
    CHECK(Judge(facts) == Verdict::TooOld);
}

TEST(gear_auction_hold_book_ages_pieces_and_forgets_the_gone_ones)
{
    HoldBook book;
    bool isNew = false;
    CHECK(book.Age(7, 1001, 5000, isNew) == 0);
    CHECK(isNew);
    CHECK(book.Age(7, 1001, 5600, isNew) == 600);
    CHECK(!isNew);
    CHECK(book.Age(7, 1002, 5600, isNew) == 0);
    CHECK(isNew);
    CHECK(book.Held(7) == 2);

    // Only 1002 is still held: 1001 was listed or sold.
    book.Keep(7, { 1002 });
    CHECK(book.Held(7) == 1);
    book.Keep(7, {});
    CHECK(book.Held(7) == 0);

    // Another bot is left alone.
    book.Age(8, 1001, 5600, isNew);
    book.Keep(7, {});
    CHECK(book.Held(8) == 1);
}

TEST(gear_auction_verdict_names_are_stable_for_the_log)
{
    CHECK(std::string(Name(Verdict::Hold)) == "hold");
    CHECK(std::string(Name(Verdict::BelowVendor)) == "does not beat the vendor");
}
