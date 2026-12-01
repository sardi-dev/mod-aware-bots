#include "TestHarness.h"
#include "DuelPacePolicy.h"

// BT-760: a bot with an accepted duel paces like a bot in combat (docs/duels/audit-2026-11-30.md).

TEST(duel_pace_accepted_duel_paces_like_combat)
{
    CHECK(DuelPace::PacesLikeCombat(false, false, true));
    CHECK(DuelPace::PacesLikeCombat(true, false, false));
    CHECK(DuelPace::PacesLikeCombat(false, true, false));
    CHECK(!DuelPace::PacesLikeCombat(false, false, false));
}

TEST(duel_pace_a_request_alone_is_not_a_fight)
{
    CHECK(!DuelPace::DuelAccepted(false, false, 0));
    CHECK(!DuelPace::DuelAccepted(true, true, 0));    // requested, not answered yet
    CHECK(!DuelPace::DuelAccepted(true, false, 100)); // no opponent
    CHECK(DuelPace::DuelAccepted(true, true, 100));   // countdown running or fight on
}

// BT-761: the rogue's class chain leaves Stealth to the opener and Sprint to the 1v1 engine.
TEST(duel_pace_stealth_is_not_tried_in_combat)
{
    CHECK(DuelPace::StealthWorthTrying(false));
    CHECK(!DuelPace::StealthWorthTrying(true));
}

TEST(duel_pace_class_speed_spell_waits_for_the_engine_in_a_1v1)
{
    CHECK(DuelPace::ClassSpeedAllowed(false));  // dungeons and the open world keep the class chain
    CHECK(!DuelPace::ClassSpeedAllowed(true));
}

TEST(duel_pace_the_requester_wakes_for_the_countdown)
{
    CHECK(DuelPace::CappedWait(15000, true) == DuelPace::DUEL_WAIT_CAP_MS);
    CHECK(DuelPace::CappedWait(300, true) == 300);
    CHECK(DuelPace::CappedWait(15000, false) == 15000);  // no accepted duel: the wait stays
}
