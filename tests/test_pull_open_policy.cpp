#include "TestHarness.h"
#include "PullOpenPolicy.h"

using namespace PullOpenPolicy;

TEST(pull_open_waits_for_the_tanks_first_hit)
{
    // Slave Pens 2026-11-30: the mark was engaged in the second it was set (the tank started its attack), the tank had no
    // threat yet, and Hunter's Mark, Holy Shock and the pet opened 1 to 8 s before the tank's Judgement.
    CHECK(WaitsForTank(false, true, false, false, 0));
    CHECK(WaitsForTank(false, true, false, false, TANK_OPEN_WAIT_MS - 1));
    // The tank has hit: the usual threat limits take over.
    CHECK(!WaitsForTank(false, true, true, false, 0));
    // The wait is capped: a tank that never arrives must not hold the group.
    CHECK(!WaitsForTank(false, true, false, false, TANK_OPEN_WAIT_MS));
    CHECK(!WaitsForTank(false, true, false, false, 60000));
}

TEST(pull_open_never_waits_when_the_group_is_hit_or_has_no_tank)
{
    // A mob on the healer or on a damage dealer is a defence.
    CHECK(!WaitsForTank(false, true, false, true, 0));
    // No living tank: nothing to wait for (a dead tank, a group without one).
    CHECK(!WaitsForTank(false, false, false, false, 0));
    // The tank itself never waits for itself.
    CHECK(!WaitsForTank(true, true, false, false, 0));
    CHECK(!WaitApplies(true, true, false, false));
    CHECK(WaitApplies(false, true, false, false));
}

TEST(pull_open_wait_counts_from_the_first_look_and_forgets_old_fights)
{
    CHECK(!Forgotten(0));
    CHECK(!Forgotten(FORGET_MS - 1));
    CHECK(Forgotten(FORGET_MS));
    // The forget time is longer than the wait, so a target asked about every tick keeps its first-look clock.
    CHECK(FORGET_MS > TANK_OPEN_WAIT_MS);
}

TEST(pull_open_area_spell_does_not_wake_a_pack_nobody_pulled)
{
    // Slave Pens: Frost Nova and Blizzard first touched three Wastewalkers that had not been pulled.
    CHECK(AreaWakesBystanders(false, false, 3));
    CHECK(AreaWakesBystanders(false, false, 1));
    CHECK(!AreaWakesBystanders(false, false, 0));
    // The target hits the bot: its own defence (Frost Nova on the mob that is on it).
    CHECK(!AreaWakesBystanders(false, true, 3));
    // The tank's area threat is its job.
    CHECK(!AreaWakesBystanders(true, false, 3));
}

TEST(pull_open_names_the_attacks_that_start_by_themselves)
{
    CHECK(IsAutoAttackSpell("auto shot"));
    CHECK(IsAutoAttackSpell("shoot"));
    CHECK(IsAutoAttackSpell("throw"));
    CHECK(!IsAutoAttackSpell("arcane shot"));
    CHECK(!IsAutoAttackSpell("hunter's mark"));
}
