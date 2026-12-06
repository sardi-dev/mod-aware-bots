#include "TestHarness.h"
#include "ErrandPolicy.h"

using ErrandPolicy::Errand;

namespace
{
ErrandPolicy::Town BigCity()
{
    ErrandPolicy::Town town;
    town.repairer = town.vendor = town.trainer = town.mailbox = town.banker = town.auctioneer = town.innkeeper = true;
    return town;
}
}  // namespace

TEST(errand_policy_needs_come_first)
{
    ErrandPolicy::Town town = BigCity();
    town.needsRepair = town.needsVendor = town.needsTraining = town.hasMail = true;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Repair);
    town.needsRepair = false;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Vendor);
    town.needsVendor = false;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Trainer);
    town.needsTraining = false;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Mailbox);
}
TEST(errand_policy_a_need_without_its_npc_falls_to_idling)
{
    ErrandPolicy::Town town;
    town.needsRepair = true;
    town.innkeeper = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Inn);
    CHECK(ErrandPolicy::Choose(ErrandPolicy::Town(), 10) == Errand::None);
}
TEST(errand_policy_idle_errands_follow_their_weights)
{
    ErrandPolicy::Town const town = BigCity();
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Bank);
    CHECK(ErrandPolicy::Choose(town, 29) == Errand::Bank);
    CHECK(ErrandPolicy::Choose(town, 30) == Errand::Auction);
    CHECK(ErrandPolicy::Choose(town, 60) == Errand::Inn);
    CHECK(ErrandPolicy::Choose(town, 85) == Errand::Mailbox);
    CHECK(ErrandPolicy::Choose(town, 99) == Errand::Mailbox);
}
TEST(errand_policy_stays_and_gestures_like_a_player)
{
    CHECK(ErrandPolicy::DwellMs(Errand::Inn, 0) == 60000);
    CHECK(ErrandPolicy::DwellMs(Errand::Inn, 99) == 180000);
    CHECK(ErrandPolicy::DwellMs(Errand::Vendor, 99) <= 20000);
    CHECK(ErrandPolicy::DwellMs(Errand::Auction, 50) > ErrandPolicy::DwellMs(Errand::Repair, 50));
    CHECK(ErrandPolicy::SitsThere(Errand::Inn));
    CHECK(!ErrandPolicy::SitsThere(Errand::Bank));
    CHECK(ErrandPolicy::NextGestureMs(0) == 20000);
    CHECK(ErrandPolicy::NextGestureMs(99) == 60000);
}
TEST(errand_policy_leaves_town_after_a_few_errands)
{
    CHECK(ErrandPolicy::AnotherErrand(1, 59));
    CHECK(!ErrandPolicy::AnotherErrand(1, 60));
    CHECK(ErrandPolicy::AnotherErrand(2, 29));
    CHECK(!ErrandPolicy::AnotherErrand(2, 30));
    CHECK(!ErrandPolicy::AnotherErrand(3, 0));
}

TEST(errand_a_soak_bot_whose_visit_is_due_goes_to_the_auction_house_before_idling)
{
    ErrandPolicy::Town town;
    town.auctioneer = true;
    town.banker = true;
    town.innkeeper = true;
    town.mailbox = true;
    town.auctionDue = true;
    for (uint32_t roll = 0; roll < 100; ++roll)
        CHECK(ErrandPolicy::Choose(town, roll) == ErrandPolicy::Errand::Auction);

    // Needs come first, as before.
    town.needsRepair = true;
    town.repairer = true;
    CHECK(ErrandPolicy::Choose(town, 50) == ErrandPolicy::Errand::Repair);
}

TEST(errand_a_due_visit_needs_an_auctioneer_in_reach)
{
    ErrandPolicy::Town town;
    town.banker = true;
    town.auctionDue = true;
    CHECK(ErrandPolicy::Choose(town, 0) == ErrandPolicy::Errand::Bank);
}
TEST(errand_policy_craft_comes_after_the_needs_and_before_idling)
{
    ErrandPolicy::Town town = BigCity();
    town.needsCraft = town.craftSpot = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Craft);
    town.hasMail = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Mailbox);
    town.hasMail = false;
    town.needsTraining = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Trainer);
    town.needsTraining = false;
    town.auctionDue = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Auction);
}
TEST(errand_policy_craft_needs_a_spot)
{
    ErrandPolicy::Town town = BigCity();
    town.needsCraft = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Bank);
    town.needsCraft = false;
    town.craftSpot = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Bank);
    CHECK(std::string(ErrandPolicy::Name(Errand::Craft)) == "craft");
    CHECK(ErrandPolicy::DwellMs(Errand::Craft, 0) == 30000);
    CHECK(ErrandPolicy::DwellMs(Errand::Craft, 99) == 60000);
    CHECK(!ErrandPolicy::SitsThere(Errand::Craft));
}
TEST(errand_policy_profession_follows_the_class_trainer_and_comes_before_mail)
{
    ErrandPolicy::Town town = BigCity();
    town.needsProfession = town.professionTrainer = true;
    town.hasMail = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Profession);
    town.needsTraining = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Trainer);
    town.needsTraining = false;
    town.needsVendor = true;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Vendor);
    town.needsVendor = false;
    town.professionTrainer = false;
    CHECK(ErrandPolicy::Choose(town, 0) == Errand::Mailbox);
    CHECK(std::string(ErrandPolicy::Name(Errand::Profession)) == "profession");
    CHECK(ErrandPolicy::DwellMs(Errand::Profession, 0) == 20000);
    CHECK(ErrandPolicy::DwellMs(Errand::Profession, 99) == 40000);
    // The older dwell times are unchanged.
    CHECK(ErrandPolicy::DwellMs(Errand::Repair, 99) == 20000 && ErrandPolicy::DwellMs(Errand::Repair, 0) == 10000);
    CHECK(!ErrandPolicy::SitsThere(Errand::Profession));
}

TEST(errand_policy_gear_errand_comes_after_the_needs_and_before_mail)
{
    ErrandPolicy::Town town = BigCity();
    town.needsGear = town.gearVendor = town.hasMail = true;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Gear);
    town.needsTraining = true;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Trainer);
    town.needsTraining = false;
    town.needsVendor = true;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Vendor);
    town.needsVendor = false;
    town.needsRepair = true;
    CHECK(ErrandPolicy::Choose(town, 50) == Errand::Repair);
}

TEST(errand_policy_gear_errand_needs_a_vendor_with_an_upgrade)
{
    ErrandPolicy::Town town = BigCity();
    town.needsGear = true;
    town.gearVendor = false;
    CHECK(ErrandPolicy::Choose(town, 50) != Errand::Gear);
    town.needsGear = false;
    town.gearVendor = true;
    CHECK(ErrandPolicy::Choose(town, 50) != Errand::Gear);
}

TEST(errand_policy_gear_errand_is_quick_like_the_vendor_errand)
{
    CHECK(ErrandPolicy::DwellMs(Errand::Gear, 0) == 10000);
    CHECK(ErrandPolicy::DwellMs(Errand::Gear, 99) == 20000);
    CHECK(std::string(ErrandPolicy::Name(Errand::Gear)) == "gear");
    CHECK(!ErrandPolicy::SitsThere(Errand::Gear));
}
