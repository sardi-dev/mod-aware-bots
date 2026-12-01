#include "DisenchantPolicy.h"
#include "TestHarness.h"

using namespace DisenchantPolicy;

namespace
{
Facts Green()
{
    Facts f;
    f.weaponOrArmor = true;
    f.quality = QUALITY_UNCOMMON;
    f.hasDisenchantLoot = true;
    f.requiredSkill = 25;
    f.vendorTripWouldSell = true;
    return f;
}
}  // namespace

TEST(disenchant_the_core_rules_decide_what_can_be_done)
{
    CHECK(CoreAllows(Green(), 25));
    CHECK(!CoreAllows(Green(), 24));
    Facts poor = Green(); poor.quality = 1;
    Facts legendary = Green(); legendary.quality = 5;
    Facts potion = Green(); potion.weaponOrArmor = false;
    Facts noLoot = Green(); noLoot.hasDisenchantLoot = false;
    Facts never = Green(); never.requiredSkill = NEVER;
    CHECK(!CoreAllows(poor, 600) && !CoreAllows(legendary, 600) && !CoreAllows(potion, 600));
    CHECK(!CoreAllows(noLoot, 600) && !CoreAllows(never, 600));
    Facts epic = Green(); epic.quality = QUALITY_EPIC;
    CHECK(CoreAllows(epic, 25));
}

TEST(disenchant_only_what_the_vendor_trip_would_sell)
{
    Facts kept = Green();
    kept.vendorTripWouldSell = false;
    CHECK(!Worth(kept, 300));
    CHECK(Worth(Green(), 300));
}

TEST(disenchant_a_tradable_rare_or_epic_goes_to_the_vendor_trip_and_the_auction)
{
    Facts blue = Green(); blue.quality = QUALITY_RARE;
    Facts epic = Green(); epic.quality = QUALITY_EPIC;
    CHECK(!Worth(blue, 300) && !Worth(epic, 300));
    blue.soulbound = epic.soulbound = true;
    CHECK(Worth(blue, 300) && Worth(epic, 300));
    Facts greenBound = Green(); greenBound.soulbound = true;
    CHECK(Worth(greenBound, 300));
}

TEST(disenchant_a_low_skill_does_not_try_what_it_cannot_do)
{
    Facts high = Green(); high.requiredSkill = 225;
    CHECK(!Worth(high, 200));
    CHECK(Worth(high, 225));
}

TEST(disenchant_the_easier_item_goes_first)
{
    Facts easy = Green(); easy.requiredSkill = 1;
    Facts hard = Green(); hard.requiredSkill = 100;
    CHECK(Before(easy, hard) && !Before(hard, easy));
    Facts sameSkillBlue = Green(); sameSkillBlue.requiredSkill = 1; sameSkillBlue.quality = QUALITY_RARE;
    CHECK(Before(easy, sameSkillBlue) && !Before(sameSkillBlue, easy));
    CHECK(!Before(easy, easy));
}

TEST(disenchant_a_bot_looks_and_runs_at_a_pace)
{
    CHECK(MayLook(false, 0, 0));
    CHECK(!MayLook(true, 1000, 1000 + CHECK_GAP_MS - 1));
    CHECK(MayLook(true, 1000, 1000 + CHECK_GAP_MS));
    CHECK(MayStartRun(false, 0, 0));
    CHECK(!MayStartRun(true, 1000, 1000 + RUN_GAP_MS - 1));
    CHECK(MayStartRun(true, 1000, 1000 + RUN_GAP_MS));
    // The millisecond clock wraps.
    CHECK(ElapsedMs(0xFFFFFFFFu - 9999u, 5000u) == 15000u);
}

TEST(disenchant_a_run_is_bounded_by_casts_and_failures)
{
    CHECK(RunMayContinue(0, 0));
    CHECK(RunMayContinue(RUN_MAX_CASTS - 1, RUN_MAX_FAILED - 1));
    CHECK(!RunMayContinue(RUN_MAX_CASTS, 0));
    CHECK(!RunMayContinue(1, RUN_MAX_FAILED));
}
