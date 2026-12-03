#include "TestHarness.h"
#include "../src/strategy/dungeons/MopTjsPolicy.h"

TEST(mop_tjs_wash_away_beam_covers_the_core_cone)
{
    using namespace MopTjsPolicy;
    // The core hits a quarter turn in front of Mari: 45 degrees to each side, so the old 20 degree margin was inside it.
    CHECK(WashAwayHalfAngle() > PI / 4.0f);
    CHECK(WashAwayHalfAngle() > 20.0f * PI / 180.0f);
    // The lead is the turn of 0.6 s (about 11 degrees), not a second quarter.
    CHECK(WashAwayHalfAngle() < PI / 4.0f + 0.25f);
    CHECK_NEAR(WASH_AWAY_TURN_PER_SECOND, 18.0f * PI / 180.0f, 0.001f);
}

TEST(mop_tjs_hydrolance_side_follows_the_facing_the_script_sets)
{
    using namespace MopTjsPolicy;
    CHECK(SideFromFacing(1.23f) == HydrolanceSide::Bottom);
    CHECK(SideFromFacing(3.55f) == HydrolanceSide::Right);
    CHECK(SideFromFacing(5.25f) == HydrolanceSide::Left);
    // A facing a little off (the unit turns by its own steps) still maps to the nearest side.
    CHECK(SideFromFacing(3.3f) == HydrolanceSide::Right);
    CHECK(SideFromFacing(5.6f) == HydrolanceSide::Left);
    CHECK(SideFromFacing(0.5f) == HydrolanceSide::Bottom);
    // The wrap at 2 pi: 6.5 is nearer the bottom facing (1.23 + 2 pi = 7.51) than the left one (5.25).
    CHECK(SideFromFacing(6.5f) == HydrolanceSide::Bottom);
}

TEST(mop_tjs_hydrolance_blast_stays_live_just_after_the_ripples)
{
    using namespace MopTjsPolicy;
    CHECK(BlastStillLive(1000, 1000));
    CHECK(BlastStillLive(1000 + 250, 1000));       // the blast itself, 250 ms after the aura ends
    CHECK(BlastStillLive(1000 + 799, 1000));
    CHECK(!BlastStillLive(1000 + 800, 1000));
    CHECK(!BlastStillLive(1000 + 5000, 1000));
    // The millisecond clock wraps: the difference, not the order, decides.
    CHECK(BlastStillLive(100u, 0xFFFFFF00u));
    CHECK(!BlastStillLive(2000u, 0xFFFFFF00u));
}

TEST(mop_tjs_hydrolance_blast_points_sit_on_the_rim_a_melee_bot_uses)
{
    using namespace MopTjsPolicy;
    float const roomX = 1046.941f;
    float const roomY = -2560.606f;
    for (int i = 0; i < HYDROLANCE_BLAST_POINTS; ++i)
    {
        float const rx = HYDROLANCE_BLAST_RIGHT[i][0] - roomX;
        float const ry = HYDROLANCE_BLAST_RIGHT[i][1] - roomY;
        float const lx = HYDROLANCE_BLAST_LEFT[i][0] - roomX;
        float const ly = HYDROLANCE_BLAST_LEFT[i][1] - roomY;
        // Just outside Mari's 16.5 yd body reach: where the bots stand to hit her.
        CHECK(std::sqrt(rx * rx + ry * ry) > HYDROLANCE_BODY_REACH);
        CHECK(std::sqrt(lx * lx + ly * ly) > HYDROLANCE_BODY_REACH);
        CHECK(std::sqrt(rx * rx + ry * ry) < HYDROLANCE_BODY_REACH + HYDROLANCE_BLAST_RADIUS);
        CHECK(std::sqrt(lx * lx + ly * ly) < HYDROLANCE_BODY_REACH + HYDROLANCE_BLAST_RADIUS);
    }
    CHECK(HYDROLANCE_LANE_END > 12.0f);
}

TEST(mop_tjs_jade_fire_pool_is_the_spell_radius)
{
    CHECK_NEAR(MopTjsPolicy::JADE_FIRE_RADIUS, 3.5f, 0.001f);
}

TEST(mop_tjs_figments_every_fighter_but_the_healer)
{
    using namespace MopTjsPolicy;
    CHECK(FigmentFocus(true, false, false));
    CHECK(!FigmentFocus(false, false, false));  // the Sha is hittable: no switch
    CHECK(!FigmentFocus(true, true, false));    // a healer keeps healing
    CHECK(!FigmentFocus(true, false, true));    // already on one: stay
}

TEST(mop_tjs_figment_choice_closest_to_bursting_then_healer_then_near)
{
    using namespace MopTjsPolicy;
    CHECK(FigmentScore(20, false, 10.0f) > FigmentScore(5, false, 2.0f));
    // The one on a healer beats an equally full one elsewhere, and a slightly fuller one as well.
    CHECK(FigmentScore(10, true, 20.0f) > FigmentScore(10, false, 2.0f));
    CHECK(FigmentScore(10, true, 20.0f) > FigmentScore(14, false, 2.0f));
    // Among equals the nearer wins.
    CHECK(FigmentScore(10, false, 3.0f) > FigmentScore(10, false, 9.0f));
    // Stacks past the burst point do not outrank anything beyond it.
    CHECK_NEAR(FigmentScore(60, false, 0.0f), FigmentScore(GATHERING_DOUBT_BURST, false, 0.0f), 0.001f);
}

TEST(mop_tjs_the_bottom_blast_covers_the_rim_where_the_proof_group_stood)
{
    using namespace MopTjsPolicy;
    // Build 76: the group at (1057.7, -2540.3), the leader at (1057.9, -2542.2) and the hunter at (1058.6, -2546.8) were hit.
    CHECK(InBlast(HydrolanceSide::Bottom, 1057.7f, -2540.3f));
    CHECK(InBlast(HydrolanceSide::Bottom, 1057.9f, -2542.2f));
    CHECK(InBlast(HydrolanceSide::Bottom, 1058.6f, -2546.8f));
    // The staging spot of the route fix, 20 yd from the nearest stalker, is clear even with a margin.
    CHECK(!InBlast(HydrolanceSide::Bottom, 1056.0f, -2517.3f, 2.0f));
}

TEST(mop_tjs_each_side_has_its_own_blast_points)
{
    using namespace MopTjsPolicy;
    int count = 0;
    CHECK(BlastPoints(HydrolanceSide::Bottom, count) != nullptr && count == 10);
    CHECK(BlastPoints(HydrolanceSide::Left, count) != nullptr && count == 5);
    CHECK(BlastPoints(HydrolanceSide::Right, count) != nullptr && count == 5);
    CHECK_NEAR(BlastRadius(HydrolanceSide::Bottom), 8.0f, 0.001f);
    CHECK_NEAR(BlastRadius(HydrolanceSide::Left), 5.0f, 0.001f);
    CHECK(InBlast(HydrolanceSide::Left, 1061.4f, -2570.7f));
    CHECK(!InBlast(HydrolanceSide::Left, 1057.7f, -2540.3f));
}

TEST(mop_tjs_only_the_two_path_refusals_allow_the_checked_step)
{
    using namespace MopTjsPolicy;
    CHECK(RefusalAllowsDirectStep("no ground height or no path found near the spot (segment through the air, type 0x1)"));
    CHECK(RefusalAllowsDirectStep("path not walkable (bare shortcut)"));
    CHECK(!RefusalAllowsDirectStep("duplicate move (same spot within the wait)"));
    CHECK(!RefusalAllowsDirectStep("path blocked by a closed door"));
    CHECK(!RefusalAllowsDirectStep("movement not allowed"));
    CHECK(!RefusalAllowsDirectStep(""));
}

TEST(mop_tjs_a_failed_avoid_step_lets_the_other_actions_walk_for_three_seconds)
{
    using namespace MopTjsPolicy;
    CHECK(AvoidSilencesMovement(true, false, 5000, 0));          // the avoid step has not failed: silence the rest
    CHECK(!AvoidSilencesMovement(false, false, 5000, 0));        // no way out: nothing to wait for
    CHECK(!AvoidSilencesMovement(true, true, 5000, 4000));       // the step failed 1 s ago
    CHECK(AvoidSilencesMovement(true, true, 5000 + AVOID_FAILED_HOLD_MS, 5000));  // asked again after the hold
    CHECK(!AvoidSilencesMovement(true, true, 100u, 0xFFFFFF00u));  // the clock wrapped, the failure is 0.4 s old
}

namespace
{
MopTjsPolicy::AddCandidate Add(bool water, bool onMember, bool unreachable, float distance)
{
    MopTjsPolicy::AddCandidate add;
    add.isWater = water;
    add.onGroupMember = onMember;
    add.recentlyUnreachable = unreachable;
    add.distance = distance;
    return add;
}
}

TEST(mop_tjs_an_add_on_a_group_member_comes_before_a_far_water)
{
    // Build 77: three droplets on the healer, the next water 40 yd away.
    MopTjsPolicy::AddCandidate const adds[] = {Add(true, false, false, 40.0f), Add(false, true, false, 6.0f),
                                               Add(false, true, false, 3.0f)};
    CHECK(MopTjsPolicy::PickAdd(adds, 3) == 2);
}

TEST(mop_tjs_a_water_comes_before_a_droplet_that_is_not_on_anyone)
{
    MopTjsPolicy::AddCandidate const adds[] = {Add(false, false, false, 5.0f), Add(true, false, false, 30.0f)};
    CHECK(MopTjsPolicy::PickAdd(adds, 2) == 1);
}

TEST(mop_tjs_the_nearer_of_two_waters_comes_first)
{
    MopTjsPolicy::AddCandidate const adds[] = {Add(true, false, false, 30.0f), Add(true, false, false, 12.0f)};
    CHECK(MopTjsPolicy::PickAdd(adds, 2) == 1);
}

TEST(mop_tjs_an_add_that_could_not_be_reached_waits_for_the_others)
{
    MopTjsPolicy::AddCandidate const adds[] = {Add(true, false, true, 10.0f), Add(false, false, false, 30.0f)};
    CHECK(MopTjsPolicy::PickAdd(adds, 2) == 1);
    // Alone it is still taken, so the group does not stand idle.
    CHECK(MopTjsPolicy::PickAdd(adds, 1) == 0);
    CHECK(MopTjsPolicy::PickAdd(adds, 0) == -1);
}

TEST(mop_tjs_the_unreachable_mark_ends_after_twenty_seconds)
{
    using namespace MopTjsPolicy;
    CHECK(StillUnreachable(5000, 1000));
    CHECK(StillUnreachable(1000 + UNREACHABLE_HOLD_MS - 1, 1000));
    CHECK(!StillUnreachable(1000 + UNREACHABLE_HOLD_MS, 1000));
    CHECK(!StillUnreachable(5000, 0));
    CHECK(StillUnreachable(100u, 0xFFFFFF00u));
}

TEST(mop_tjs_a_melee_bot_fights_in_melee_range_a_ranged_bot_in_sight_within_casting_range)
{
    using namespace MopTjsPolicy;
    CHECK(InAttackRange(false, true, false, 3.0f));
    CHECK(!InAttackRange(false, false, true, 21.0f));    // build 79: the tank 20 yd away with no sight
    CHECK(InAttackRange(true, false, true, RANGED_FIRING_YARDS));
    CHECK(!InAttackRange(true, false, false, 20.0f));    // the casters failed every cast with "line of sight"
    CHECK(!InAttackRange(true, false, true, RANGED_FIRING_YARDS + 0.1f));
}

TEST(mop_tjs_the_hops_close_in_step_by_step_for_a_ranged_bot_and_go_to_contact_for_a_melee_bot)
{
    using namespace MopTjsPolicy;
    CHECK_NEAR(HopStopYards(true, 0), 20.0f, 0.001f);
    CHECK_NEAR(HopStopYards(true, 1), 10.0f, 0.001f);
    CHECK_NEAR(HopStopYards(true, 2), 4.0f, 0.001f);
    CHECK_NEAR(HopStopYards(true, 3), MELEE_STOP_YARDS, 0.001f);
    CHECK_NEAR(HopStopYards(true, 40), MELEE_STOP_YARDS, 0.001f);
    CHECK_NEAR(HopStopYards(true, -1), 20.0f, 0.001f);
    for (int hops = 0; hops < 6; ++hops)
        CHECK_NEAR(HopStopYards(false, hops), MELEE_STOP_YARDS, 0.001f);
}

TEST(mop_tjs_the_hop_ends_on_the_line_to_the_add_at_the_stop_distance)
{
    using namespace MopTjsPolicy;
    float x = 0.0f, y = 0.0f;
    // Build 79: the tank on the south platform (1062.1, -2578.7), the water on the east fountain (1075.2, -2561.3).
    CHECK(HopPoint(1062.1f, -2578.7f, 1075.2f, -2561.3f, MELEE_STOP_YARDS, x, y));
    float const dx = x - 1075.2f, dy = y + 2561.3f;
    CHECK_NEAR(std::sqrt(dx * dx + dy * dy), MELEE_STOP_YARDS, 0.01f);
    // The point lies between the bot and the add.
    CHECK(x < 1075.2f && x > 1062.1f);
    CHECK(y > -2578.7f && y < -2561.3f);
}

TEST(mop_tjs_no_hop_when_the_bot_is_already_that_close)
{
    using namespace MopTjsPolicy;
    float x = 1.0f, y = 2.0f;
    CHECK(!HopPoint(0.0f, 0.0f, 3.0f, 0.0f, MELEE_STOP_YARDS, x, y));
    CHECK_NEAR(x, 1.0f, 0.0f);   // untouched
    CHECK(!HopPoint(0.0f, 0.0f, 3.4f, 0.0f, MELEE_STOP_YARDS, x, y));   // within the stop plus the slack
    CHECK(HopPoint(0.0f, 0.0f, 3.6f, 0.0f, MELEE_STOP_YARDS, x, y));
}

TEST(mop_tjs_the_tank_opens_on_an_idle_add_the_others_wait_for_him_for_twelve_seconds)
{
    using namespace MopTjsPolicy;
    CHECK(OpenerMayAttack(true, false, true, false, 0));         // the tank
    CHECK(OpenerMayAttack(false, true, true, false, 0));         // the add already fights somebody
    CHECK(OpenerMayAttack(false, false, false, false, 0));       // no tank to wait for
    CHECK(OpenerMayAttack(false, false, true, true, 0));         // the tank is in melee range of it
    CHECK(!OpenerMayAttack(false, false, true, false, 0));
    CHECK(!OpenerMayAttack(false, false, true, false, OPENER_WAIT_MS - 1));
    CHECK(OpenerMayAttack(false, false, true, false, OPENER_WAIT_MS));
}

TEST(mop_tjs_a_ranged_bot_skips_the_stages_that_bring_it_too_little_nearer)
{
    using namespace MopTjsPolicy;
    // Build 79: the hunter 22 yd from the water. The 20 yd stage gains 2 yd, so it goes for the 10 yd stage.
    CHECK(HopStage(true, 0, 22.0f) == 1);
    CHECK(HopStage(true, 0, 45.0f) == 0);
    CHECK(HopStage(true, 1, 45.0f) == 1);            // stage 0 is used up
    CHECK(HopStage(true, 0, 12.0f) == 2);            // 10 yd gains 2: the 4 yd stage
    CHECK(HopStage(true, 0, 6.0f) == 3);             // only the last stage, which goes on any gain past the slack
    CHECK(HopStage(true, 0, 3.4f) == -1);            // inside the last stop plus the slack
    CHECK(HopStage(true, APPROACH_MAX_HOPS, 45.0f) == -1);
}

TEST(mop_tjs_a_melee_bot_has_one_kind_of_hop_to_contact)
{
    using namespace MopTjsPolicy;
    CHECK(HopStage(false, 0, 21.0f) == 0);
    CHECK(HopStage(false, 2, 21.0f) == 2);
    CHECK(HopStage(false, 0, 3.4f) == -1);
    CHECK(HopStage(false, APPROACH_MAX_HOPS, 21.0f) == -1);
    CHECK(HopStage(false, -3, 21.0f) == 0);
}

TEST(mop_tjs_a_long_hop_is_cut_at_twenty_five_yards_from_the_bot)
{
    using namespace MopTjsPolicy;
    float x = 0.0f, y = 0.0f;
    CHECK(HopPoint(0.0f, 0.0f, 60.0f, 0.0f, MELEE_STOP_YARDS, x, y));
    CHECK_NEAR(x, HOP_MAX_YARDS, 0.01f);
    CHECK_NEAR(y, 0.0f, 0.01f);
    // Exactly at the cap the hop still ends at the stop.
    CHECK(HopPoint(0.0f, 0.0f, HOP_MAX_YARDS + MELEE_STOP_YARDS, 0.0f, MELEE_STOP_YARDS, x, y));
    CHECK_NEAR(x, HOP_MAX_YARDS, 0.01f);
}

TEST(mop_tjs_the_ground_at_a_landing_must_exist_and_fit_the_line)
{
    using namespace MopTjsPolicy;
    // Halfway between a bot at z 178 and an add at z 174: expected 176.
    CHECK_NEAR(ExpectedHopZ(178.0f, 174.0f, 20.0f, 10.0f), 176.0f, 0.001f);
    CHECK_NEAR(ExpectedHopZ(178.0f, 174.0f, 20.0f, 30.0f), 174.0f, 0.001f);   // never past the add
    CHECK(GroundFitsHop(true, 176.5f, 176.0f, 10.0f));
    CHECK(!GroundFitsHop(true, 170.2f, 176.0f, 10.0f));    // the pool floor under a ledge: the bot would hover
    CHECK(!GroundFitsHop(false, 176.0f, 176.0f, 10.0f));   // no ground found
    CHECK(GroundFitsHop(true, 175.2f, 174.0f, 3.0f) == true);
    CHECK(!GroundFitsHop(true, 175.6f, 174.0f, 3.0f));     // near the add the add's own level is tight
    CHECK(GroundFitsHop(true, 175.6f, 174.0f, 12.0f));
}

TEST(mop_tjs_a_hop_does_not_land_in_water_unless_the_add_stands_in_it)
{
    using namespace MopTjsPolicy;
    CHECK(LandsInWater(true, false));
    CHECK(!LandsInWater(true, true));
    CHECK(!LandsInWater(false, false));
}

TEST(mop_tjs_a_stalled_walk_shelves_the_add_only_when_no_hop_is_left_or_a_check_refused)
{
    using namespace MopTjsPolicy;
    CHECK(ShelveAfterStall(HopResult::Exhausted));
    CHECK(ShelveAfterStall(HopResult::Refused));
    // A droplet, or a bot that cannot move for a moment, keeps its walk by path and its hops.
    CHECK(!ShelveAfterStall(HopResult::NotApplicable));
    CHECK(!ShelveAfterStall(HopResult::Hopped));
}
