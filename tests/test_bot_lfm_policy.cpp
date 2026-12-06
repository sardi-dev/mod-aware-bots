/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BotLfmPolicy.h"
#include "TestHarness.h"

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
