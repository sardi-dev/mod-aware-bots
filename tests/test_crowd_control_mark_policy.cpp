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

TEST(cc_mark_pick_prefers_casters_then_farthest)
{
    using namespace CrowdControlMarkPolicy;
    Pick pick;
    pick.Add(5, 8, true);
    pick.Add(4, 10, false);
    pick.Add(9, 10, true);
    pick.Add(7, 10, true);
    CHECK(pick.guid == 7);
    // A caster beats a farther melee creature, whatever the order of the candidates.
    pick.Add(3, 4, true, true);
    CHECK(pick.guid == 3);
    pick.Add(2, 30, true, false);
    CHECK(pick.guid == 3);
    // Two casters: the farther one, then the lower guid.
    pick.Add(6, 9, true, true);
    CHECK(pick.guid == 6);
    pick.Add(5, 9, true, true);
    CHECK(pick.guid == 5);
    // An ineligible caster (immune, boss, marked) is never picked.
    pick.Add(1, 99, false, true);
    CHECK(pick.guid == 5);
    Pick melee;
    melee.Add(2, 30, true, false);
    melee.Add(3, 4, true, true);
    CHECK(melee.guid == 3);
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

TEST(cc_mark_controller_without_sight_walks_closer)
{
    using namespace CrowdControlMarkPolicy;
    // In sight the normal distance stands.
    CHECK(ApproachFor(25.0f, 20.0f, true) == 25.0f);
    // Inside the spell's distance but without sight: the reach asks for a few yards closer than now (BT-796), so it moves.
    CHECK(ApproachFor(25.0f, 20.0f, false) == 14.0f);
    CHECK(ApproachFor(25.0f, 20.0f, false) < 20.0f);
    // Never closer than the standoff, which stays outside the pack's aggro radius of about 20 yd for a caster at range.
    CHECK(ApproachFor(25.0f, 14.0f, false) == LOS_STANDOFF_YARDS);
    // Never farther than the normal distance: a long way off the walk keeps the usual stop.
    CHECK(ApproachFor(25.0f, 60.0f, false) == 25.0f);
    // Sap walks to melee reach whatever the sight.
    CHECK(ApproachFor(5.0f, 20.0f, false) == 5.0f);
}
