/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BotLfmPolicy.h"
#include "TestHarness.h"

using BotLfmPolicy::Finish;

TEST(bot_lfm_the_first_request_of_a_player_is_never_refused_for_its_age)
{
    CHECK(BotLfmPolicy::RetryOpen(false, 0, 1000, 300));
    CHECK(BotLfmPolicy::RetryOpen(false, 1000, 1000, 300));
}

TEST(bot_lfm_regression_a_request_is_judged_against_the_previous_one_not_against_itself)
{
    // The old order wrote the request time first and then asked: the "previous" time was now, so every request was 0 seconds old.
    std::int64_t const now = 5000;
    CHECK(!BotLfmPolicy::RetryOpen(true, now, now, 300));
    // Judged before it is written down, a first request passes.
    bool asked = false;
    std::int64_t last = 0;
    CHECK(BotLfmPolicy::RetryOpen(asked, last, now, 300));
    asked = true;
    last = now;
    // The same player again a minute later is held back, after five minutes it may ask again.
    CHECK(!BotLfmPolicy::RetryOpen(asked, last, now + 60, 300));
    CHECK(!BotLfmPolicy::RetryOpen(asked, last, now + 299, 300));
    CHECK(BotLfmPolicy::RetryOpen(asked, last, now + 300, 300));
}

TEST(bot_lfm_a_clock_that_went_back_holds_a_retry_until_the_interval_passes_again)
{
    CHECK(!BotLfmPolicy::RetryOpen(true, 1000, 900, 300));
}

TEST(bot_lfm_a_player_is_involved_as_a_member_or_with_a_fresh_invite_only)
{
    CHECK(BotLfmPolicy::PlayerInvolved(true, false, 0, 1000, 60));
    CHECK(BotLfmPolicy::PlayerInvolved(false, true, 990, 1000, 60));
    CHECK(BotLfmPolicy::PlayerInvolved(false, true, 941, 1000, 60));
    CHECK(!BotLfmPolicy::PlayerInvolved(false, true, 940, 1000, 60));  // the invite expired
    CHECK(!BotLfmPolicy::PlayerInvolved(false, true, 1100, 1000, 60)); // a stamp from the future
    // A refused or full request holds no invite: nobody is involved.
    CHECK(!BotLfmPolicy::PlayerInvolved(false, false, 0, 1000, 60));
}

TEST(bot_lfm_a_member_steps_out_only_where_the_party_gathers_and_out_of_a_fight)
{
    CHECK(BotLfmPolicy::MayStepOut(false, false, true));
    CHECK(!BotLfmPolicy::MayStepOut(true, false, true));
    CHECK(!BotLfmPolicy::MayStepOut(false, true, true));
    CHECK(!BotLfmPolicy::MayStepOut(false, false, false));
}

TEST(bot_lfm_the_end_of_the_recruiting_never_walks_a_casual_role_in_with_a_player)
{
    // Nothing casual in the group: go, whoever is there.
    CHECK(BotLfmPolicy::AtFinish(false, false, 0) == Finish::Go);
    CHECK(BotLfmPolicy::AtFinish(true, false, 0) == Finish::Go);
    CHECK(BotLfmPolicy::AtFinish(false, true, 0) == Finish::Go);
    // A party of bots only goes as it is.
    CHECK(BotLfmPolicy::AtFinish(false, false, 2) == Finish::Go);
    // A player in the group waits for the release; one that is only invited is refused politely.
    CHECK(BotLfmPolicy::AtFinish(true, false, 1) == Finish::WaitForRelease);
    CHECK(BotLfmPolicy::AtFinish(true, true, 1) == Finish::WaitForRelease);
    CHECK(BotLfmPolicy::AtFinish(false, true, 1) == Finish::RefuseInvited);
}
