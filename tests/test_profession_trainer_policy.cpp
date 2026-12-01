#include "ProfessionTrainerPolicy.h"
#include "TestHarness.h"

using namespace ProfessionTrainerPolicy;
using BotProfessionProgress::StoredPair;

namespace
{
constexpr std::uint32_t MINING = 186, TAILORING = 197, FISHING = 356, ALCHEMY = 171;
bool Everyone(Spawn const&) { return true; }
}  // namespace

TEST(profession_trainer_wants_the_first_pair_skill_it_lacks)
{
    StoredPair const pair = {MINING, true, TAILORING, true};
    CHECK(WantedSkill(pair, false, false, 2) == MINING);
    CHECK(WantedSkill(pair, true, false, 1) == TAILORING);
    CHECK(WantedSkill(pair, false, true, 1) == MINING);
    CHECK(WantedSkill(pair, true, true, 0) == 0);
}

TEST(profession_trainer_wants_nothing_without_a_free_slot_or_a_primary_pair)
{
    StoredPair const pair = {MINING, true, TAILORING, true};
    CHECK(WantedSkill(pair, false, false, 0) == 0);
    // A stored secondary id or an empty pair is never a profession to learn at this errand.
    CHECK(WantedSkill(StoredPair{FISHING, false, 0, false}, false, false, 2) == 0);
    CHECK(WantedSkill(StoredPair{0, false, 0, false}, false, false, 2) == 0);
    CHECK(WantedSkill(StoredPair{FISHING, false, ALCHEMY, true}, false, false, 2) == ALCHEMY);
}

TEST(profession_trainer_tries_are_spaced)
{
    CHECK(TryDue(false, 0, 0));
    CHECK(!TryDue(true, 1000, 1000 + TRY_GAP_MS - 1));
    CHECK(TryDue(true, 1000, 1000 + TRY_GAP_MS));
    // The millisecond clock wraps.
    CHECK(!TryDue(true, 0xFFFFFFFFu - 4999u, 5000u));
    CHECK(TryDue(true, 0xFFFFFFFFu - TRY_GAP_MS, 5000u));
}

TEST(profession_trainer_the_first_rank_needs_a_few_copper)
{
    CHECK(!Affordable(9));
    CHECK(Affordable(10));
    CHECK(Affordable(100000));
}

TEST(profession_trainer_a_far_trip_stays_on_its_map_and_ends)
{
    CHECK(FarTripMayContinue(0, 1000, true));
    CHECK(!FarTripMayContinue(0, 1000, false));
    CHECK(!FarTripMayContinue(0, FAR_TRIP_MAX_MS, true));
    CHECK(FAR_ARRIVE_YARDS < 200.0f);  // inside the 200 yard errand scan
}

TEST(profession_trainer_skill_bits_cover_the_eleven_primary_skills_once)
{
    std::uint32_t all = 0;
    for (std::uint32_t skill : {164u, 165u, 171u, 182u, 186u, 197u, 202u, 333u, 393u, 755u, 773u})
    {
        CHECK(SkillBit(skill) != 0);
        CHECK(!(all & SkillBit(skill)));
        all |= SkillBit(skill);
    }
    // Secondary skills and nonsense have no bit: this errand is for the primary pair only.
    CHECK(SkillBit(FISHING) == 0 && SkillBit(185) == 0 && SkillBit(129) == 0 && SkillBit(0) == 0);
}

TEST(profession_trainer_nearest_spawn_on_the_map_that_teaches_the_skill)
{
    std::vector<Spawn> spawns;
    Spawn a; a.entry = 10; a.map = 0; a.x = 100; a.skills = SkillBit(MINING);                // 100 yd, mining
    Spawn b; b.entry = 11; b.map = 0; b.x = 50; b.skills = SkillBit(TAILORING);              // nearer, wrong skill
    Spawn c; c.entry = 12; c.map = 1; c.x = 10; c.skills = SkillBit(MINING);                 // nearest, wrong map
    Spawn d; d.entry = 13; d.map = 0; d.x = 400; d.skills = SkillBit(MINING) | SkillBit(TAILORING);
    spawns = {a, b, c, d};
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, MINING, 2500.0f, Everyone) == 0);
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, TAILORING, 2500.0f, Everyone) == 1);
    CHECK(NearestSpawn(spawns, 1, 0, 0, 0, MINING, 2500.0f, Everyone) == 2);
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, ALCHEMY, 2500.0f, Everyone) == -1);
    // Out of reach, a skill with no bit, nothing on the map.
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, MINING, 90.0f, Everyone) == -1);
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, FISHING, 2500.0f, Everyone) == -1);
    CHECK(NearestSpawn(spawns, 530, 0, 0, 0, MINING, 2500.0f, Everyone) == -1);
}

TEST(profession_trainer_the_caller_decides_who_is_friendly_and_ties_are_stable)
{
    std::vector<Spawn> spawns;
    Spawn a; a.entry = 20; a.faction = 1; a.x = 100; a.skills = SkillBit(MINING);
    Spawn b; b.entry = 19; b.faction = 2; b.x = -100; b.skills = SkillBit(MINING);           // same distance, lower entry
    Spawn c; c.entry = 30; c.faction = 1; c.x = 300; c.skills = SkillBit(MINING);
    spawns = {a, b, c};
    auto const horde = [](Spawn const& s) { return s.faction == 2; };
    auto const alliance = [](Spawn const& s) { return s.faction == 1; };
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, MINING, 2500.0f, Everyone) == 1);
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, MINING, 2500.0f, horde) == 1);
    CHECK(NearestSpawn(spawns, 0, 0, 0, 0, MINING, 2500.0f, alliance) == 0);
}

TEST(profession_trainer_a_need_raises_the_wandering_draw_and_a_switched_off_status_stays_off)
{
    CHECK(WanderNpcWeight(10, false, false) == 10);
    CHECK(WanderNpcWeight(10, true, false) == DRAW_WEIGHT_FIRST_RANK);
    CHECK(WanderNpcWeight(10, false, true) == DRAW_WEIGHT_CRAFT);
    CHECK(WanderNpcWeight(10, true, true) == DRAW_WEIGHT_FIRST_RANK);
    CHECK(DRAW_WEIGHT_FIRST_RANK > DRAW_WEIGHT_CRAFT);
    // A weight already above the need's stays; 0 (or less) is the config's way of switching the status off.
    CHECK(WanderNpcWeight(90, true, false) == 90);
    CHECK(WanderNpcWeight(0, true, true) == 0);
    CHECK(WanderNpcWeight(-1, true, false) == -1);
}

TEST(profession_trainer_a_bot_with_a_trade_to_learn_may_wander_with_no_npcs_around)
{
    CHECK(WanderNpcAvailable(true, false));
    CHECK(!WanderNpcAvailable(false, false));
    CHECK(WanderNpcAvailable(false, true));
}

TEST(profession_trainer_no_trainer_on_the_map_waits_longer_than_a_normal_try)
{
    CHECK(NO_TRAINER_GAP_MS > TRY_GAP_MS);
    CHECK(!TryDue(true, 1000, 1000 + TRY_GAP_MS, NO_TRAINER_GAP_MS));
    CHECK(TryDue(true, 1000, 1000 + NO_TRAINER_GAP_MS, NO_TRAINER_GAP_MS));
    CHECK(TryDue(true, 1000, 1000 + TRY_GAP_MS));
}

TEST(profession_trainer_a_walk_across_the_map_is_allowed_and_keeps_its_status)
{
    // Kalimdor towns lie 3000 to 4500 yards apart; at 7 yards a second that is 7 to 11 minutes.
    CHECK(FAR_TRAINER_YARDS >= 4000.0f);
    CHECK(FAR_TRIP_MAX_MS >= 10u * 60u * 1000u);
    CHECK(FAR_STATUS_MS >= FAR_TRIP_MAX_MS);
    CHECK(HUB_TRIP_GAP_MS > TRY_GAP_MS);
}

TEST(profession_trainer_the_town_for_a_crafting_visit_is_the_nearest_innkeeper_on_the_map)
{
    std::vector<Spawn> hubs;
    Spawn a; a.entry = 1; a.map = 1; a.x = 3000; a.skills = HUB_BIT;
    Spawn b; b.entry = 2; b.map = 1; b.x = 1000; b.skills = HUB_BIT;
    Spawn c; c.entry = 3; c.map = 0; c.x = 10; c.skills = HUB_BIT;           // nearest, other map
    Spawn d; d.entry = 4; d.map = 1; d.x = 200; d.skills = SkillBit(MINING);  // a trainer, not a town
    hubs = {a, b, c, d};
    CHECK(NearestSpawnByMask(hubs, 1, 0, 0, 0, HUB_BIT, HUB_YARDS, Everyone) == 1);
    CHECK(NearestSpawnByMask(hubs, 1, 2900, 0, 0, HUB_BIT, HUB_YARDS, Everyone) == 0);
    CHECK(NearestSpawnByMask(hubs, 1, 0, 0, 0, HUB_BIT, 500.0f, Everyone) == -1);
    CHECK(NearestSpawnByMask(hubs, 1, 0, 0, 0, 0, HUB_YARDS, Everyone) == -1);
    // The hub bit is no skill bit.
    for (std::uint32_t skill : {164u, 165u, 171u, 182u, 186u, 197u, 202u, 333u, 393u, 755u, 773u})
        CHECK(!(SkillBit(skill) & HUB_BIT));
}
