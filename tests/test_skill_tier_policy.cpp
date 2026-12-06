/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "SkillTierPolicy.h"
#include "TestHarness.h"

using BotSkillMath::Tier;
namespace Policy = SkillTierPolicy;

TEST(skill_tier_codes_round_trip)
{
    for (Tier tier : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
    {
        Tier back = Tier::CASUAL;
        CHECK(Policy::TierFromCode(Policy::CodeOf(tier), back));
        CHECK(back == tier);
        CHECK(Policy::CodeOf(tier) != Policy::CODE_NONE);
    }
}

TEST(skill_tier_codes_outside_the_range_are_nothing)
{
    Tier tier = Tier::GOOD;
    CHECK(!Policy::TierFromCode(Policy::CODE_NONE, tier));
    CHECK(!Policy::TierFromCode(4, tier));
    CHECK(!Policy::TierFromCode(0xFFFFFFFFu, tier));
    CHECK(tier == Tier::GOOD);
}

TEST(skill_tier_effective_is_the_better_of_seeded_and_stored)
{
    // Nothing stored: the seeded tier.
    for (Tier seeded : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
        CHECK(Policy::Effective(seeded, Policy::CODE_NONE) == seeded);

    // A promotion lifts a casual bot, and an older stored tier never lowers a bot whose seeded tier is better.
    CHECK(Policy::Effective(Tier::CASUAL, Policy::CodeOf(Tier::GOOD)) == Tier::GOOD);
    CHECK(Policy::Effective(Tier::CASUAL, Policy::CodeOf(Tier::EXPERT)) == Tier::EXPERT);
    CHECK(Policy::Effective(Tier::GOOD, Policy::CodeOf(Tier::EXPERT)) == Tier::EXPERT);
    CHECK(Policy::Effective(Tier::EXPERT, Policy::CodeOf(Tier::CASUAL)) == Tier::EXPERT);
    CHECK(Policy::Effective(Tier::GOOD, Policy::CodeOf(Tier::CASUAL)) == Tier::GOOD);
    // A stored value that is not a code is ignored.
    CHECK(Policy::Effective(Tier::GOOD, 77) == Tier::GOOD);
}

TEST(skill_tier_a_stored_tier_keeps_a_bot_up_when_the_shares_change)
{
    // ADR 0037: a bot that played at a tier keeps at least that tier whatever the shares become later; only a bot with
    // no stored tier follows the new shares.
    BotSkillMath::Shares const strict{ 5, 20 };
    BotSkillMath::Shares const loose{ 50, 40 };
    for (std::uint32_t guid = 1; guid < 400; ++guid)
    {
        Tier const before = BotSkillMath::TierOf(guid, strict);
        Tier const after = BotSkillMath::TierOf(guid, loose);
        Tier const kept = Policy::Effective(after, Policy::CodeOf(before));
        CHECK(Policy::Better(kept, before) == kept);
        CHECK(Policy::Better(kept, after) == kept);
        CHECK(Policy::Effective(after, Policy::CODE_NONE) == after);
    }
}

TEST(skill_tier_promotion_is_a_step_up_only)
{
    CHECK(Policy::IsPromotion(Tier::CASUAL, Tier::GOOD));
    CHECK(Policy::IsPromotion(Tier::CASUAL, Tier::EXPERT));
    CHECK(Policy::IsPromotion(Tier::GOOD, Tier::EXPERT));
    CHECK(!Policy::IsPromotion(Tier::GOOD, Tier::CASUAL));
    CHECK(!Policy::IsPromotion(Tier::EXPERT, Tier::GOOD));
    CHECK(!Policy::IsPromotion(Tier::GOOD, Tier::GOOD));
    CHECK(!Policy::IsPromotion(Tier::EXPERT, Tier::EXPERT));
    CHECK(Policy::NextUp(Tier::CASUAL) == Tier::GOOD);
    CHECK(Policy::NextUp(Tier::GOOD) == Tier::EXPERT);
    CHECK(Policy::NextUp(Tier::EXPERT) == Tier::EXPERT);
}

TEST(skill_tier_cache_starts_empty_and_holds_a_code)
{
    Policy::Cache cache;
    CHECK(cache.code.load() == Policy::CODE_NONE);
    cache.code.store(Policy::CodeOf(Tier::GOOD));
    Tier tier = Tier::CASUAL;
    CHECK(Policy::TierFromCode(cache.code.load(), tier));
    CHECK(tier == Tier::GOOD);
}

TEST(skill_tier_stored_life_fits_the_signed_column_and_outlasts_the_session_values)
{
    // playerbots_random_bots.validIn is INT(11): a signed 32 bit number of seconds.
    CHECK(Policy::STORED_LIFETIME_SECONDS < 2147483647u);
    CHECK(Policy::STORED_LIFETIME_SECONDS > 365u * 24u * 3600u);
}
