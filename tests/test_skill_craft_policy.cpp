#include "SkillCraftPolicy.h"
#include "TestHarness.h"

using namespace SkillCraftPolicy;

namespace
{
constexpr uint32_t FIRST_AID = 129;
constexpr uint32_t COOKING = 185;

// Linen Bandage (3275), from SkillLineAbility.dbc: orange from 1, yellow 40, grey 60; one Linen Cloth.
Candidate LinenBandage(uint32_t value, uint32_t cap = 75)
{
    Candidate c;
    c.spell = 3275;
    c.skill = FIRST_AID;
    c.skillValue = value;
    c.skillMax = cap;
    c.required = 1;
    c.yellowFrom = 40;
    c.greyFrom = 60;
    c.reagentUnits = 1;
    c.reagentsOwned = true;
    c.toolsOwned = true;
    return c;
}

// Charred Wolf Meat (2538): orange from 1, yellow 45, grey 85; cooking fire; one Stringy Wolf Meat.
Candidate CharredWolfMeat(uint32_t value, uint32_t cap = 75)
{
    Candidate c;
    c.spell = 2538;
    c.skill = COOKING;
    c.skillValue = value;
    c.skillMax = cap;
    c.required = 1;
    c.yellowFrom = 45;
    c.greyFrom = 85;
    c.focus = FOCUS_COOKING_FIRE;
    c.reagentUnits = 1;
    c.reagentsOwned = true;
    c.toolsOwned = true;
    return c;
}
}  // namespace

TEST(skill_craft_colours_follow_the_core_thresholds)
{
    CHECK(ColorOf(1, 40, 60) == Color::Orange);
    CHECK(ColorOf(39, 40, 60) == Color::Orange);
    CHECK(ColorOf(40, 40, 60) == Color::Yellow);
    CHECK(ColorOf(49, 40, 60) == Color::Yellow);
    CHECK(ColorOf(50, 40, 60) == Color::Green);
    CHECK(ColorOf(59, 40, 60) == Color::Green);
    CHECK(ColorOf(60, 40, 60) == Color::Grey);
    CHECK(ChancePercent(Color::Orange) == 100);
    CHECK(ChancePercent(Color::Yellow) == 75);
    CHECK(ChancePercent(Color::Green) == 25);
    CHECK(ChancePercent(Color::Grey) == 0);
}

TEST(skill_craft_a_recipe_gives_skill_only_below_cap_and_grey)
{
    CHECK(GivesSkill(LinenBandage(1)));
    CHECK(GivesSkill(LinenBandage(59)));
    CHECK(!GivesSkill(LinenBandage(60)));
    // At the cap of the rank the bot has, no point can come until a trainer teaches the next rank.
    CHECK(!GivesSkill(LinenBandage(40, 40)));
    Candidate noReagents = LinenBandage(1);
    noReagents.reagentsOwned = false;
    CHECK(!GivesSkill(noReagents));
    Candidate noTool = LinenBandage(1);
    noTool.toolsOwned = false;
    CHECK(!GivesSkill(noTool));
    // The recipe asks more skill than the bot has.
    Candidate tooHigh = LinenBandage(10);
    tooHigh.required = 40;
    CHECK(!GivesSkill(tooHigh));
}

TEST(skill_craft_picks_the_surest_point_then_the_cheapest)
{
    std::vector<Candidate> list;
    list.push_back(LinenBandage(45));                    // yellow
    Candidate heavy = LinenBandage(45);
    heavy.spell = 3276;
    heavy.required = 40;
    heavy.yellowFrom = 80;
    heavy.greyFrom = 100;
    heavy.reagentUnits = 2;
    list.push_back(heavy);                               // orange for the same bot
    Pick const pick = Choose(list, 0, false);
    CHECK(pick.found);
    CHECK(pick.index == 1);
    CHECK(pick.color == Color::Orange);

    // Same colour: the recipe with fewer reagents, then the lower spell id.
    std::vector<Candidate> twins;
    Candidate a = LinenBandage(10);
    a.spell = 9000;
    a.reagentUnits = 2;
    Candidate b = LinenBandage(10);
    b.spell = 9001;
    b.reagentUnits = 1;
    Candidate c = LinenBandage(10);
    c.spell = 8999;
    c.reagentUnits = 1;
    twins.push_back(a);
    twins.push_back(b);
    twins.push_back(c);
    CHECK(Choose(twins, 0, false).index == 2);
}

TEST(skill_craft_the_lagging_skill_wins_a_tie)
{
    Candidate cook = CharredWolfMeat(20);
    cook.focus = FOCUS_NONE;
    Candidate aid = LinenBandage(10);
    std::vector<Candidate> list = {cook, aid};
    CHECK(Choose(list, 0, false).index == 1);
    list = {aid, cook};
    CHECK(Choose(list, 0, false).index == 0);
}

TEST(skill_craft_a_station_recipe_needs_its_station)
{
    std::vector<Candidate> list = {CharredWolfMeat(5)};
    CHECK(!Choose(list, 0, false).found);
    CHECK(!Choose(list, StationBit(FOCUS_ANVIL), false).found);
    CHECK(Choose(list, StationBit(FOCUS_COOKING_FIRE), false).found);
    // A smithy has an anvil and a forge side by side.
    CHECK(Choose(list, StationBit(FOCUS_ANVIL) | StationBit(FOCUS_COOKING_FIRE), false).found);
    // Planning an errand ignores the station: that is what the errand goes to find.
    CHECK(Choose(list, 0, true).found);

    // At the fire the station recipe and the free one compete on colour alone.
    list.push_back(LinenBandage(55));
    Pick const pick = Choose(list, StationBit(FOCUS_COOKING_FIRE), false);
    CHECK(pick.found && pick.index == 0 && pick.color == Color::Orange);
    CHECK(Choose(list, 0, false).index == 1);
}

TEST(skill_craft_nothing_to_make_picks_nothing)
{
    CHECK(!Choose({}, 0, true).found);
    std::vector<Candidate> grey = {LinenBandage(70), CharredWolfMeat(90, 150)};
    CHECK(!Choose(grey, StationBit(FOCUS_COOKING_FIRE), true).found);
}

TEST(skill_craft_visits_are_spaced)
{
    CHECK(VisitGapMs(0) == VISIT_GAP_MIN_MS);
    CHECK(VisitGapMs(99) == VISIT_GAP_MAX_MS);
    CHECK(VisitDue(false, 0, VisitGapMs(50), 0));
    CHECK(!VisitDue(true, 1000, VISIT_GAP_MIN_MS, 1000 + VISIT_GAP_MIN_MS - 1));
    CHECK(VisitDue(true, 1000, VISIT_GAP_MIN_MS, 1000 + VISIT_GAP_MIN_MS));
    // The millisecond clock wraps: 10 s before the wrap to 5 s after is 15 s.
    CHECK(ElapsedMs(0xFFFFFFFFu - 9999u, 5000u) == 15000u);
    CHECK(EMPTY_VISIT_GAP_MS > VISIT_GAP_MAX_MS);
    CHECK(RETRY_GAP_MS < VISIT_GAP_MIN_MS);
}

TEST(skill_craft_a_visit_is_bounded)
{
    CHECK(VisitMayContinue(0, 0, 100, 100));
    CHECK(VisitMayContinue(VISIT_MAX_CASTS - 1, 0, 0, 1000));
    CHECK(!VisitMayContinue(VISIT_MAX_CASTS, 0, 0, 1000));
    CHECK(!VisitMayContinue(5, VISIT_MAX_FAILED_CASTS, 0, 1000));
    CHECK(VisitMayContinue(5, 2, 0, VISIT_MAX_MS - 1));
    CHECK(!VisitMayContinue(5, 0, 0, VISIT_MAX_MS));
    CHECK(BagsHaveRoom(84));
    CHECK(!BagsHaveRoom(85));
}

TEST(skill_craft_a_visit_ends_when_nothing_is_cast_for_a_while)
{
    CHECK(VisitWorking(3, 0, 0, 5000, 5000 + VISIT_IDLE_MS - 1));
    CHECK(!VisitWorking(3, 0, 0, 5000, 5000 + VISIT_IDLE_MS));
    CHECK(!VisitWorking(VISIT_MAX_CASTS, 0, 0, 5000, 6000));
    CHECK(StationBit(FOCUS_COOKING_FIRE) == 16u);
    CHECK(StationBit(0) == 0u);
    CHECK(StationBit(40) == 0u);
}

TEST(skill_craft_only_plain_recipes_are_indexed)
{
    CHECK(IsPlainRecipe(true, true, false, 0, 1));
    CHECK(!IsPlainRecipe(false, true, false, 0, 1));    // not a trade spell
    CHECK(!IsPlainRecipe(true, false, false, 0, 1));    // makes no item
    CHECK(!IsPlainRecipe(true, true, true, 0, 1));      // enchants an item or needs a target
    CHECK(!IsPlainRecipe(true, true, false, 20 * 60 * 60 * 1000, 1));  // a transmute with its long cooldown
    CHECK(!IsPlainRecipe(true, true, false, 0, 0));     // no reagent: not a craft from owned goods
}

TEST(skill_craft_a_station_must_be_reachable)
{
    CHECK(FocusReachable(10));
    CHECK(FocusReachable(8));
    CHECK(FocusReachable(7));
    CHECK(!FocusReachable(6));
    CHECK(!FocusReachable(2));
}

TEST(skill_craft_foci_come_best_first_and_once)
{
    // A bot that can make a bandage (yellow at 45) and two fire recipes (orange): the fire first, then no station.
    Candidate fireA = CharredWolfMeat(5);
    Candidate fireB = CharredWolfMeat(5);
    fireB.spell = 2540;
    std::vector<Candidate> list = {LinenBandage(45), fireA, fireB};
    std::vector<uint32_t> const foci = OrderedFoci(list);
    CHECK(foci.size() == 2);
    CHECK(foci[0] == FOCUS_COOKING_FIRE);
    CHECK(foci[1] == 0);

    // Equal colour: the recipe with fewer reagents decides, then the lower focus id.
    Candidate anvil = CharredWolfMeat(5);
    anvil.focus = FOCUS_ANVIL;
    anvil.reagentUnits = 4;
    std::vector<Candidate> same = {anvil, CharredWolfMeat(5)};
    CHECK(OrderedFoci(same)[0] == FOCUS_COOKING_FIRE);

    // A grey recipe offers nothing.
    CHECK(OrderedFoci({LinenBandage(70)}).empty());
    CHECK(OrderedFoci({}).empty());
}
