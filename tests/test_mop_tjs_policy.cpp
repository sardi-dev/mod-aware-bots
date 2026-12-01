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
