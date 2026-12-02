#include "TestHarness.h"
#include "CrowdControlMarkPolicy.h"

TEST(cc_mark_types)
{
    using namespace CrowdControlMarkPolicy;
    using CrowdControlDutyPolicy::Spell;
    CHECK(TypeFits(Spell::Sap, Type::Demon, false));
    CHECK(!TypeFits(Spell::Sap, Type::Demon, true));
    CHECK(!TypeFits(Spell::Sap, Type::Undead, false));
    CHECK(TypeFits(Spell::ShackleUndead, Type::Undead, false));
    CHECK(!TypeFits(Spell::ShackleUndead, Type::Humanoid, false));
    CHECK(TypeFits(Spell::Hibernate, Type::Dragonkin, false));
    CHECK(!TypeFits(Spell::Hibernate, Type::Humanoid, false));
    CHECK(TypeFits(Spell::Polymorph, Type::Beast, false));
    CHECK(!TypeFits(Spell::Polymorph, Type::Demon, false));
    CHECK(TypeFits(Spell::Hex, Type::Humanoid, false));
    CHECK(!TypeFits(Spell::Hex, Type::Undead, false));
    CHECK(TypeFits(Spell::Repentance, Type::Giant, false));
    CHECK(!TypeFits(Spell::Repentance, Type::Beast, false));
    CHECK(TypeFits(Spell::FreezingTrap, Type::Other, false));
    CHECK(!TypeFits(Spell::Cyclone, Type::Beast, false));
}

TEST(cc_mark_pack_gate_and_count)
{
    using namespace CrowdControlMarkPolicy;
    CHECK(!PackEligible(2));
    CHECK(PackEligible(3));
    CHECK(PackEligible(11));
    // The skull and two more: one control, so two mobs stay for the tank; four or more: two controls.
    CHECK(ControlsWanted(2) == 0);
    CHECK(ControlsWanted(3) == 1);
    CHECK(ControlsWanted(4) == 2);
    CHECK(ControlsWanted(11) == 2);
    CHECK(CanAdd(0, 3));
    CHECK(!CanAdd(1, 3));
    CHECK(CanAdd(1, 4));
    CHECK(!CanAdd(2, 4));
    CHECK(!CanAdd(0, 2));
}

TEST(cc_mark_pick_prefers_casters_then_the_pack_centre)
{
    using namespace CrowdControlMarkPolicy;
    // The distance is from the pack centre and the nearest wins (BT-798): it stays within the controller's reach longest.
    Pick pick;
    pick.Add(5, 8, true);
    pick.Add(4, 2, false);
    pick.Add(9, 3, true);
    pick.Add(7, 3, true);
    CHECK(pick.guid == 7);
    // A caster beats a nearer melee creature, whatever the order of the candidates.
    pick.Add(3, 9, true, true);
    CHECK(pick.guid == 3);
    pick.Add(2, 1, true, false);
    CHECK(pick.guid == 3);
    // Two casters: the nearer one, then the lower guid.
    pick.Add(6, 5, true, true);
    CHECK(pick.guid == 6);
    pick.Add(5, 5, true, true);
    CHECK(pick.guid == 5);
    // An ineligible caster (immune, boss, marked) is never picked.
    pick.Add(1, 0, false, true);
    CHECK(pick.guid == 5);
    Pick melee;
    melee.Add(2, 1, true, false);
    melee.Add(3, 9, true, true);
    CHECK(melee.guid == 3);
}

TEST(cc_mark_pick_skips_a_walking_mob)
{
    using namespace CrowdControlMarkPolicy;
    // Underbog, 2026-12-01: a patrolling bat 12 yd from the skull was marked and left the mage's range. A mob that walks
    // is never picked, even the only caster or the nearest to the centre.
    Pick pick;
    pick.Add(10, 0, true, true, true);
    CHECK(pick.guid == 0);
    pick.Add(11, 7, true, false, false);
    CHECK(pick.guid == 11);
    pick.Add(12, 1, true, true, true);
    CHECK(pick.guid == 11);
}

TEST(cc_mark_centre_is_the_mean_of_the_standing_pack)
{
    using namespace CrowdControlMarkPolicy;
    Centre none;
    CHECK(none.Count() == 0);
    CHECK(none.Distance(10, 10) == 0.0f);
    Centre centre;
    centre.Add(0, 0);
    centre.Add(10, 0);
    centre.Add(5, 6);
    CHECK(centre.Count() == 3);
    // Mean (5, 2): the mob at (5, 6) is 4 yd from it, the one at (0, 0) a little over 5.
    CHECK(centre.Distance(5, 6) < centre.Distance(0, 0));
    CHECK(centre.Distance(5, 2) < 0.001f);
    // A far walker is left out by the caller, so it cannot drag the centre away from the pack.
    Centre pack;
    pack.Add(0, 0);
    pack.Add(4, 0);
    CHECK(pack.Distance(2, 0) < 0.001f);
}

TEST(cc_mark_wait_clock_runs_through_a_patrol_hold)
{
    using namespace CrowdControlMarkPolicy;
    // BT-797, Utgarde Keep 2026-12-01: marks at 11:13:20 (t=0), the wait ran to t=8, the patrol hold held t=9 to t=20, the
    // pull came at t=24. The marks stay through the hold and the wait clock is not restarted by it.
    // A control that has not landed by the cap is dropped at once, also when a hold passed meanwhile ...
    CHECK(DropUnsetAtCap(2, 0, 20));
    CHECK(!WaitsForControls(2, 0, 20));
    // ... and no later wait is added after the hold: restarting the clock would have kept the group standing until t=28
    // in front of a patrol with controllers that had cast nothing in 20 s.
    CHECK(!WaitsForControls(2, 0, 20));
    // A control that landed during the hold costs no wait and is not dropped.
    CHECK(!WaitsForControls(2, 2, 20));
    CHECK(!DropUnsetAtCap(2, 2, 20));
    // One that landed and one that did not: only the unset one is dropped.
    CHECK(DropUnsetAtCap(2, 1, 20));
}

TEST(cc_mark_human_leader_with_only_skull_gets_proposals)
{
    using namespace CrowdControlMarkPolicy;
    // BT-715: a leader who marks only the skull (and the cross) does not own the control plan.
    CHECK(!LeftToHuman(true, false));
    CHECK(!LeftToHuman(false, false));
    // A human mark from star to square does, and the tank leaves the pack alone.
    CHECK(LeftToHuman(true, true));
    // Bots only: the marks on those icons are the tank's own, so they never hand it over.
    CHECK(!LeftToHuman(false, true));
    CHECK(LAST_HUMAN_ICON == 5);
    CHECK(LAST_HUMAN_ICON < 6);
}

TEST(cc_mark_wait_ends_when_set_or_capped)
{
    using namespace CrowdControlMarkPolicy;
    CHECK(WaitsForControls(2, 0, 0));
    CHECK(WaitsForControls(2, 1, 5));
    CHECK(!WaitsForControls(2, 2, 1));
    CHECK(!WaitsForControls(0, 0, 0));
    CHECK(WaitsForControls(1, 0, long(CC_WAIT_SECONDS) - 1));
    CHECK(!WaitsForControls(1, 0, long(CC_WAIT_SECONDS)));
    // A cast of 1.7 s after a walk of a few yards fits well in the cap that three seconds did not.
    CHECK(CC_WAIT_SECONDS >= 6);
}

TEST(cc_mark_release_when_only_controlled_mobs_stand)
{
    using namespace CrowdControlMarkPolicy;
    // fightStarted, skullGone, uncontrolledAttackers, controlsAlive, clearSince, now
    CHECK(!ReleaseDue(false, true, 0, 2, 100, 110));
    CHECK(!ReleaseDue(true, false, 0, 2, 100, 110));
    CHECK(!ReleaseDue(true, true, 1, 2, 100, 110));
    CHECK(!ReleaseDue(true, true, 0, 0, 100, 110));
    CHECK(!ReleaseDue(true, true, 0, 2, 0, 110));
    CHECK(!ReleaseDue(true, true, 0, 2, 100, 100 + RELEASE_SECONDS - 1));
    CHECK(ReleaseDue(true, true, 0, 2, 100, 100 + RELEASE_SECONDS));
    CHECK(ReleaseDue(true, true, 0, 1, 100, 200));
}

TEST(cc_mark_trap_is_awaited_only_when_launched)
{
    using namespace CrowdControlMarkPolicy;
    // BT-796: a launched trap freezes the mob before the pull, so the tank waits for it; a trap at the hunter's feet shows nothing.
    CHECK(AwaitsControl(false, false));
    CHECK(AwaitsControl(false, true));
    CHECK(AwaitsControl(true, true));
    CHECK(!AwaitsControl(true, false));
}

TEST(cc_mark_unset_controls_are_dropped_at_the_cap)
{
    using namespace CrowdControlMarkPolicy;
    // The owner's wait is 8 s: at the cap a control that has not landed no longer holds the pull and the mark goes.
    CHECK(!DropUnsetAtCap(2, 2, 100));
    CHECK(!DropUnsetAtCap(0, 0, 100));
    CHECK(!DropUnsetAtCap(1, 0, long(CC_WAIT_SECONDS) - 1));
    CHECK(DropUnsetAtCap(1, 0, long(CC_WAIT_SECONDS)));
    CHECK(DropUnsetAtCap(2, 1, long(CC_WAIT_SECONDS) + 3));
    // The wait and the drop are one boundary: exactly one of them is true for an unmet wait.
    for (long t = 0; t < 20; ++t)
        CHECK(WaitsForControls(2, 1, t) != DropUnsetAtCap(2, 1, t));
}

TEST(cc_mark_controller_without_sight_walks_closer_but_not_into_the_aggro)
{
    using namespace CrowdControlMarkPolicy;
    float const aggro = 20.0f + AGGRO_MARGIN_YARDS;
    // In sight the normal distance stands.
    CHECK(ApproachFor(25.0f, 20.0f, true, aggro) == 25.0f);
    CHECK(ApproachFor(35.0f, 50.0f, true, aggro) == 35.0f);
    // Out of sight at 40 yd, a hunter's trap reaching 35: a step of 6 yd closer, not past the normal distance.
    CHECK(ApproachFor(35.0f, 55.0f, false, aggro) == 35.0f);
    CHECK(ApproachFor(35.0f, 40.0f, false, aggro) == 34.0f);
    CHECK(ApproachFor(35.0f, 34.8f, false, aggro) < 34.8f);
    // Never inside the aggro radius plus the margin: build 71's hunter walked to 22.5 yd and woke the pack.
    CHECK(ApproachFor(35.0f, 27.0f, false, aggro) == aggro);
    CHECK(ApproachFor(35.0f, 22.5f, false, aggro) == aggro);
    // A controller at the standoff without sight stays: walking would be a walk to contact.
    CHECK(CanStepCloser(35.0f, 40.0f, false, aggro));
    CHECK(!CanStepCloser(35.0f, aggro, false, aggro));
    CHECK(!CanStepCloser(35.0f, aggro + STANDOFF_SLACK_YARDS, false, aggro));
    CHECK(CanStepCloser(35.0f, aggro + STANDOFF_SLACK_YARDS + 0.1f, false, aggro));
    // In sight the controller always walks to its spell's distance.
    CHECK(CanStepCloser(35.0f, aggro, true, aggro));
    // Sap walks to melee reach whatever the sight and the standoff.
    CHECK(ApproachFor(5.0f, 20.0f, false, aggro) == 5.0f);
    CHECK(CanStepCloser(5.0f, 10.0f, false, aggro));
    // A mage's Polymorph (30 yd, normal distance 25) is above the standoff of a mob with a 20 yd aggro radius.
    CHECK(BoundedByStandoff(25.0f, aggro));
}

TEST(cc_mark_sight_search_is_rate_limited)
{
    using namespace CrowdControlMarkPolicy;
    CHECK(SightSearchDue(0, 5000));
    CHECK(!SightSearchDue(5000, 5000 + SIGHT_RETRY_MS - 1));
    CHECK(SightSearchDue(5000, 5000 + SIGHT_RETRY_MS));
}

TEST(cc_mark_sight_rings_lie_between_the_standoff_and_the_spell)
{
    using namespace CrowdControlMarkPolicy;
    // Build 73 Utgarde Keep: aggro 20 + 4 margin = 24 yd, a trap reaching 35 and a Polymorph reaching 25.
    float const standoff = 20.0f + AGGRO_MARGIN_YARDS;
    SightRings trap = RingsFor(standoff, 35.0f);
    CHECK(trap.count == 3);
    CHECK(trap.yards[0] == standoff);
    CHECK(trap.yards[1] > trap.yards[0] && trap.yards[2] > trap.yards[1]);
    CHECK(trap.yards[2] == 33.0f);
    SightRings sheep = RingsFor(standoff, 25.0f);
    CHECK(sheep.count == 1);
    CHECK(sheep.yards[0] == standoff);
    // A spell that does not reach past the standoff (Sap, melee) has no ring: it walks to contact as before.
    CHECK(RingsFor(standoff, 5.0f).count == 0);
    CHECK(RingsFor(standoff, standoff).count == 0);
    // No ring is ever inside the standoff or beyond the reach.
    for (float reach = 20.0f; reach < 50.0f; reach += 1.5f)
    {
        SightRings r = RingsFor(standoff, reach);
        for (unsigned i = 0; i < r.count; ++i)
            CHECK(r.yards[i] >= standoff && r.yards[i] <= reach);
    }
}
