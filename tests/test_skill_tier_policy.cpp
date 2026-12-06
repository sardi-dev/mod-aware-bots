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

// ---------------------------------------------------------------------------------------------------------------------
// Promotion by real experience
// ---------------------------------------------------------------------------------------------------------------------

namespace
{
Policy::Stats Make(std::uint32_t duelWins, std::uint32_t duelLosses, std::uint32_t bg, std::uint32_t arena,
                   std::uint32_t boss, std::uint32_t clears)
{
    Policy::Stats stats;
    stats.duelWins = duelWins;
    stats.duelLosses = duelLosses;
    stats.bgWins = bg;
    stats.arenaWins = arena;
    stats.bossKills = boss;
    stats.clears = clears;
    return stats;
}
}  // namespace

TEST(skill_promotion_since_saturates_at_zero)
{
    Policy::Stats const delta = Policy::Since(Make(10, 5, 3, 0, 40, 7), Make(4, 9, 3, 2, 10, 1));
    CHECK(delta == Make(6, 0, 0, 0, 30, 6));
}

TEST(skill_promotion_snapshot_round_trips)
{
    Policy::Stats const stats = Make(1963, 1900, 12, 3, 4294967295u, 0);
    Policy::Stats back;
    CHECK(Policy::Decode(Policy::Encode(stats), back));
    CHECK(back == stats);
    CHECK(Policy::Encode(Make(1, 2, 3, 4, 5, 6)) == "1:2:3:4:5:6");
}

TEST(skill_promotion_snapshot_rejects_damaged_text)
{
    Policy::Stats keep = Make(9, 9, 9, 9, 9, 9);
    for (char const* text : { "", "1:2:3", "1:2:3:4:5", "1:2:3:4:5:6:7", "1:2:3:4:5:x", "1:2:3:4:5:", ":1:2:3:4:5", "-1:2:3:4:5:6",
                              "1::3:4:5:6", "99999999999:2:3:4:5:6", "4294967296:2:3:4:5:6", "1:2:3:4:5:6 ", "1.5:2:3:4:5:6" })
    {
        CHECK(!Policy::Decode(text, keep));
        CHECK(keep == Make(9, 9, 9, 9, 9, 9));
    }
}

TEST(skill_promotion_sources_follow_the_criteria_types)
{
    CHECK(Policy::SourceOf(76, false) == Policy::Source::DuelWin);
    CHECK(Policy::SourceOf(77, false) == Policy::Source::DuelLoss);
    CHECK(Policy::SourceOf(1, false) == Policy::Source::BgWin);
    CHECK(Policy::SourceOf(32, false) == Policy::Source::ArenaWinMap);
    CHECK(Policy::SourceOf(37, false) == Policy::Source::ArenaWinRated);
    // A creature kill counts only for a boss; levels, quests and the rest never count.
    CHECK(Policy::SourceOf(0, true) == Policy::Source::BossKill);
    CHECK(Policy::SourceOf(0, false) == Policy::Source::None);
    for (std::uint32_t type : { 5u, 7u, 8u, 9u, 11u, 12u, 13u, 35u, 43u, 46u, 113u, 119u })
        CHECK(Policy::SourceOf(type, true) == Policy::Source::None);
}

TEST(skill_promotion_a_boss_is_a_world_boss_an_instance_bind_or_the_boss_flag)
{
    CHECK(Policy::IsBossCreature(3, 0, 0));
    CHECK(Policy::IsBossCreature(1, 0x1, 0));
    CHECK(Policy::IsBossCreature(1, 0, 0x4));
    CHECK(Policy::IsBossCreature(1, 0x1 | 0x40, 0x4 | 0x40));
    CHECK(!Policy::IsBossCreature(0, 0, 0));
    CHECK(!Policy::IsBossCreature(1, 0, 0));      // an elite
    CHECK(!Policy::IsBossCreature(4, 0, 0x2));    // a rare
    CHECK(!Policy::IsBossCreature(1, 0x2, 0x8));  // other flags
}

TEST(skill_promotion_gatherer_takes_the_largest_counter_of_criteria_that_count_the_same_thing)
{
    Policy::Gatherer gatherer;
    // Three duel criteria hold the same wins: the largest is the number, not their sum.
    gatherer.Add(Policy::Source::DuelWin, 0, 40);
    gatherer.Add(Policy::Source::DuelWin, 0, 44);
    gatherer.Add(Policy::Source::DuelWin, 0, 30);
    gatherer.Add(Policy::Source::DuelLoss, 0, 12);
    // Battleground maps add up, the criteria of one map do not.
    gatherer.Add(Policy::Source::BgWin, 489, 3);
    gatherer.Add(Policy::Source::BgWin, 489, 3);
    gatherer.Add(Policy::Source::BgWin, 529, 2);
    gatherer.Add(Policy::Source::BgWin, 30, 5);
    // Bosses add up per creature.
    gatherer.Add(Policy::Source::BossKill, 59303, 6);
    gatherer.Add(Policy::Source::BossKill, 59303, 4);
    gatherer.Add(Policy::Source::BossKill, 59150, 3);
    gatherer.Add(Policy::Source::None, 1, 1000);
    CHECK(gatherer.Result() == Make(44, 12, 10, 0, 9, 0));
}

TEST(skill_promotion_gatherer_arena_wins_are_the_larger_of_the_maps_and_the_rated_count)
{
    Policy::Gatherer maps;
    maps.Add(Policy::Source::ArenaWinMap, 559, 4);
    maps.Add(Policy::Source::ArenaWinMap, 562, 3);
    maps.Add(Policy::Source::ArenaWinRated, 0, 5);
    CHECK(maps.Result().arenaWins == 7);

    Policy::Gatherer rated;
    rated.Add(Policy::Source::ArenaWinMap, 559, 1);
    rated.Add(Policy::Source::ArenaWinRated, 0, 5);
    rated.Add(Policy::Source::ArenaWinRated, 0, 2);
    CHECK(rated.Result().arenaWins == 5);
}

TEST(skill_promotion_gatherer_clamps_a_huge_counter)
{
    Policy::Gatherer gatherer;
    gatherer.Add(Policy::Source::DuelWin, 0, 0x1FFFFFFFFull);
    CHECK(gatherer.Result().duelWins == 0xFFFFFFFFu);
    CHECK(Policy::Gatherer().Result() == Policy::Stats());
}

TEST(skill_promotion_the_first_check_only_takes_the_snapshot)
{
    std::uint32_t const week = 7 * 24 * 3600;
    CHECK(Policy::NextStep(1000000, 0, false, week) == Policy::Step::Seed);
    // A check time without a snapshot (the data was lost) seeds again instead of promoting on nothing.
    CHECK(Policy::NextStep(1000000, 999000, false, week) == Policy::Step::Seed);
    CHECK(Policy::NextStep(1000000, 0, true, week) == Policy::Step::Seed);
}

TEST(skill_promotion_is_checked_once_a_week)
{
    std::uint32_t const week = 7 * 24 * 3600;
    std::uint32_t const last = 2000000;
    CHECK(Policy::NextStep(last + 1, last, true, week) == Policy::Step::Wait);
    CHECK(Policy::NextStep(last + week - 1, last, true, week) == Policy::Step::Wait);
    CHECK(Policy::NextStep(last + week, last, true, week) == Policy::Step::Evaluate);
    CHECK(Policy::NextStep(last + 30 * week, last, true, week) == Policy::Step::Evaluate);
    // The clock went back: wait, never evaluate on a negative age.
    CHECK(Policy::NextStep(last - 5, last, true, week) == Policy::Step::Wait);
}

TEST(skill_promotion_score_adds_the_kinds_and_caps_each_at_half_the_score_needed)
{
    Policy::PromotionConfig const config;  // 10 per clear, 2 per boss, 1 per duel, 8 per battleground, 12 per arena; 300 and 900
    Policy::Score const score = Policy::ScoreOf(Make(0, 0, 4, 2, 20, 8), config, Tier::CASUAL);
    CHECK(score.clears == 80);
    CHECK(score.bosses == 40);
    CHECK(score.bgs == 32);
    CHECK(score.arenas == 24);
    CHECK(score.duels == 0);
    CHECK(score.total == 176);
    CHECK(score.needed == 300);

    // 1000 clears are worth no more than half of what the step needs.
    CHECK(Policy::ScoreOf(Make(0, 0, 0, 0, 0, 1000), config, Tier::CASUAL).total == 150);
    CHECK(Policy::ScoreOf(Make(0, 0, 0, 0, 0, 1000), config, Tier::GOOD).total == 450);
    CHECK(Policy::ScoreOf(Make(0, 0, 0, 0, 0, 1000), config, Tier::GOOD).needed == 900);
}

TEST(skill_promotion_duels_count_only_with_enough_duels_and_a_good_record)
{
    Policy::PromotionConfig const config;
    // Too few decided duels: nothing, however clean the record.
    CHECK(Policy::ScoreOf(Make(19, 0, 0, 0, 0, 0), config, Tier::CASUAL).duels == 0);
    CHECK(Policy::ScoreOf(Make(20, 0, 0, 0, 0, 0), config, Tier::CASUAL).duels == 20);
    // 55 percent is enough for good, 54 is not (60 duels: 33 and 32 won).
    CHECK(Policy::ScoreOf(Make(33, 27, 0, 0, 0, 0), config, Tier::CASUAL).duels == 33);
    CHECK(Policy::ScoreOf(Make(32, 28, 0, 0, 0, 0), config, Tier::CASUAL).duels == 0);
    // Expert needs 65: 33 of 60 is not enough there, 39 of 60 is.
    CHECK(Policy::ScoreOf(Make(33, 27, 0, 0, 0, 0), config, Tier::GOOD).duels == 0);
    CHECK(Policy::ScoreOf(Make(39, 21, 0, 0, 0, 0), config, Tier::GOOD).duels == 39);
    // The duel kind is capped like the others.
    CHECK(Policy::ScoreOf(Make(5000, 100, 0, 0, 0, 0), config, Tier::CASUAL).duels == 150);
}

TEST(skill_promotion_one_kind_of_experience_never_promotes_alone)
{
    Policy::PromotionConfig const config;
    CHECK(Policy::Decide(Tier::CASUAL, Make(100000, 0, 0, 0, 0, 0), config, false, true).outcome == Policy::Outcome::Stays);
    CHECK(Policy::Decide(Tier::CASUAL, Make(0, 0, 0, 0, 0, 100000), config, false, true).outcome == Policy::Outcome::Stays);
    CHECK(Policy::Decide(Tier::GOOD, Make(0, 0, 100000, 0, 0, 0), config, false, true).outcome == Policy::Outcome::Stays);
}

TEST(skill_promotion_dozens_of_clears_plus_pvp_wins_promote_one_step)
{
    Policy::PromotionConfig const config;
    // 15 clears and 150 duel wins (a clean record): exactly the 300 for good.
    Policy::Decision const good = Policy::Decide(Tier::CASUAL, Make(150, 50, 0, 0, 0, 15), config, false, true);
    CHECK(good.outcome == Policy::Outcome::Promoted);
    CHECK(good.tier == Tier::GOOD);
    // One short of it stays.
    CHECK(Policy::Decide(Tier::CASUAL, Make(149, 50, 0, 0, 0, 15), config, false, true).outcome == Policy::Outcome::Stays);

    // Experience for expert does not skip a step: a casual bot with a huge record goes to good only.
    Policy::Decision const big = Policy::Decide(Tier::CASUAL, Make(2000, 100, 100, 100, 1000, 500), config, false, true);
    CHECK(big.outcome == Policy::Outcome::Promoted);
    CHECK(big.tier == Tier::GOOD);

    // 45 clears and 450 duel wins at 65 percent or better take a good bot to expert.
    Policy::Decision const expert = Policy::Decide(Tier::GOOD, Make(450, 150, 0, 0, 0, 45), config, false, true);
    CHECK(expert.outcome == Policy::Outcome::Promoted);
    CHECK(expert.tier == Tier::EXPERT);
}

TEST(skill_promotion_a_casual_bot_that_never_grows_stays_casual)
{
    Policy::PromotionConfig const config;
    Policy::Decision const decision = Policy::Decide(Tier::CASUAL, Make(2000, 100, 100, 100, 1000, 500), config, true, true);
    CHECK(decision.outcome == Policy::Outcome::NeverGrows);
    CHECK(decision.tier == Tier::CASUAL);
    // The flag matters for a casual bot only: a good bot can still become an expert.
    CHECK(Policy::Decide(Tier::GOOD, Make(2000, 100, 100, 100, 1000, 500), config, true, true).outcome == Policy::Outcome::Promoted);
}

TEST(skill_promotion_to_expert_waits_while_the_experts_are_at_their_share_plus_the_margin)
{
    Policy::PromotionConfig const config;
    Policy::Stats const plenty = Make(2000, 100, 100, 100, 1000, 500);
    Policy::Decision const held = Policy::Decide(Tier::GOOD, plenty, config, false, false);
    CHECK(held.outcome == Policy::Outcome::ExpertsFull);
    CHECK(held.tier == Tier::GOOD);
    // The cap is about experts only: casual to good is not held.
    CHECK(Policy::Decide(Tier::CASUAL, plenty, config, false, false).outcome == Policy::Outcome::Promoted);
}

TEST(skill_promotion_never_lowers_a_tier)
{
    Policy::PromotionConfig const config;
    Policy::Stats const samples[] = { Make(0, 0, 0, 0, 0, 0), Make(0, 900, 0, 0, 0, 0), Make(50, 50, 1, 0, 2, 3),
                                      Make(4000, 10, 50, 50, 500, 400) };
    for (Tier from : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
        for (Policy::Stats const& sample : samples)
            for (bool never : { false, true })
                for (bool room : { false, true })
                {
                    Policy::Decision const decision = Policy::Decide(from, sample, config, never, room);
                    CHECK(static_cast<int>(decision.tier) <= static_cast<int>(from));
                    CHECK(static_cast<int>(decision.tier) >= static_cast<int>(from) - 1);
                }
}

TEST(skill_promotion_an_expert_is_left_alone)
{
    Policy::Decision const decision =
        Policy::Decide(Tier::EXPERT, Make(5000, 0, 100, 100, 1000, 500), Policy::PromotionConfig(), false, true);
    CHECK(decision.outcome == Policy::Outcome::TopTier);
    CHECK(decision.tier == Tier::EXPERT);
}

TEST(skill_promotion_never_grows_share_is_fixed_per_guid_and_follows_the_percent)
{
    int casualSeeds = 0;
    int casualNever = 0;
    int allNever = 0;
    BotSkillMath::Shares const shares{ BotSkillMath::DEFAULT_EXPERT_PERCENT, BotSkillMath::DEFAULT_GOOD_PERCENT };
    for (std::uint32_t guid = 1; guid <= 40000; ++guid)
    {
        bool const never = Policy::NeverGrows(guid, 25);
        CHECK(never == Policy::NeverGrows(guid, 25));
        allNever += never ? 1 : 0;
        if (BotSkillMath::TierOf(guid, shares) == Tier::CASUAL)
        {
            ++casualSeeds;
            casualNever += never ? 1 : 0;
        }
        CHECK(!Policy::NeverGrows(guid, 0));
        CHECK(Policy::NeverGrows(guid, 100));
    }

    // 25 percent of everyone, and 25 percent of the casual bots too: the choice does not follow the seeded tier.
    CHECK_NEAR(allNever / 400.0, 25.0, 1.5);
    CHECK_NEAR(casualNever * 100.0 / casualSeeds, 25.0, 3.0);
}

TEST(skill_promotion_never_grows_does_not_repeat_the_tier_mix_of_the_guid)
{
    // Bots with consecutive guids must not all land on one side.
    int never = 0;
    for (std::uint32_t guid = 100; guid < 200; ++guid)
        never += Policy::NeverGrows(guid, 50) ? 1 : 0;
    CHECK(never > 25 && never < 75);
}

TEST(skill_promotion_expert_room_tests_the_count_after_the_promotion)
{
    // 20 percent share and a 5 point margin: of 100 counted bots 24 experts leave room (the 25th makes 25 percent, at the cap),
    // 25 do not (a 26th would be 26 percent).
    CHECK(Policy::ExpertRoom(24, 100, 20, 5));
    CHECK(!Policy::ExpertRoom(25, 100, 20, 5));
    CHECK(!Policy::ExpertRoom(26, 100, 20, 5));
    CHECK(Policy::ExpertRoom(0, 100, 20, 5));
    // Nobody counted: no room (no basis to say there is).
    CHECK(!Policy::ExpertRoom(0, 0, 20, 5));
    // No margin: the share itself is the limit, the promoted bot included.
    CHECK(Policy::ExpertRoom(19, 100, 20, 0));
    CHECK(!Policy::ExpertRoom(20, 100, 20, 0));
    // Big numbers do not overflow.
    CHECK(Policy::ExpertRoom(0, 0xFFFFFFF0u, 20, 5));
    CHECK(!Policy::ExpertRoom(0xFFFFFFFFu, 0xFFFFFFFFu, 20, 5));
}

TEST(skill_promotion_expert_room_in_a_small_population_never_overshoots_the_cap)
{
    // Cap 25 percent (20 + 5): 1 of 4 is allowed, 2 of 4 is not; 1 of 5 (20 percent) is allowed, 2 of 5 (40) is not.
    CHECK(Policy::ExpertRoom(0, 4, 20, 5));
    CHECK(!Policy::ExpertRoom(1, 4, 20, 5));
    CHECK(Policy::ExpertRoom(0, 5, 20, 5));
    CHECK(!Policy::ExpertRoom(1, 5, 20, 5));
    // One bot online: it alone would be 100 percent of the population, so no promotion.
    CHECK(!Policy::ExpertRoom(0, 1, 20, 5));
    CHECK(!Policy::ExpertRoom(0, 3, 20, 5));
    // The count after the promotion never exceeds the cap, for every small population.
    for (std::uint32_t counted = 1; counted <= 60; ++counted)
        for (std::uint32_t experts = 0; experts <= counted; ++experts)
            if (Policy::ExpertRoom(experts, counted, 20, 5))
                CHECK((experts + 1) * 100 <= counted * 25);
}

// ---------------------------------------------------------------------------------------------------------------------
// The owner's groups: tanks and healers come from good and expert bots
// ---------------------------------------------------------------------------------------------------------------------

#include "OwnerGroupRolePolicy.h"

TEST(owner_group_roles_casual_bots_do_not_tank_or_heal_for_a_human)
{
    CHECK(!OwnerGroupRolePolicy::MayFill(true, true, Tier::CASUAL));
    CHECK(OwnerGroupRolePolicy::MayFill(true, true, Tier::GOOD));
    CHECK(OwnerGroupRolePolicy::MayFill(true, true, Tier::EXPERT));
}

TEST(owner_group_roles_damage_dealers_keep_the_natural_mix)
{
    for (Tier tier : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
        CHECK(OwnerGroupRolePolicy::MayFill(true, false, tier));
}

TEST(owner_group_roles_the_switch_off_changes_nothing)
{
    for (Tier tier : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
    {
        CHECK(OwnerGroupRolePolicy::MayFill(false, true, tier));
        CHECK(OwnerGroupRolePolicy::MayFill(false, false, tier));
    }
}

TEST(owner_group_roles_enough_bots_remain_for_the_two_roles)
{
    // With 20 / 60 / 20 shares four in five bots may tank or heal, so a level band does not run dry.
    BotSkillMath::Shares const shares{ BotSkillMath::DEFAULT_EXPERT_PERCENT, BotSkillMath::DEFAULT_GOOD_PERCENT };
    int allowed = 0;
    for (std::uint32_t guid = 1; guid <= 10000; ++guid)
        allowed += OwnerGroupRolePolicy::MayFill(true, true, BotSkillMath::TierOf(guid, shares)) ? 1 : 0;
    CHECK_NEAR(allowed / 100.0, 80.0, 2.0);
}

TEST(owner_group_roles_a_casual_tank_declines_a_dungeon_invite_only)
{
    using OwnerGroupRolePolicy::TurnsDownInvite;
    // Inside a dungeon a casual tank or healer is turned down in character; good and expert bots and damage dealers accept.
    CHECK(TurnsDownInvite(true, true, true, Tier::CASUAL));
    CHECK(!TurnsDownInvite(true, true, true, Tier::GOOD));
    CHECK(!TurnsDownInvite(true, true, true, Tier::EXPERT));
    CHECK(!TurnsDownInvite(true, true, false, Tier::CASUAL));
    // An invite in the open world has no dungeon role in mind, and the switch off is the old behaviour.
    for (Tier tier : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
    {
        CHECK(!TurnsDownInvite(true, false, true, tier));
        CHECK(!TurnsDownInvite(false, true, true, tier));
    }
}

TEST(owner_group_roles_a_party_of_bots_only_recruits_as_before)
{
    using OwnerGroupRolePolicy::MayRecruit;
    for (Tier tier : { Tier::EXPERT, Tier::GOOD, Tier::CASUAL })
    {
        CHECK(MayRecruit(true, false, true, tier));
        CHECK(MayRecruit(true, false, false, tier));
    }
    // Once a player is in the party or being invited the tank and healer recruits follow the rule.
    CHECK(!MayRecruit(true, true, true, Tier::CASUAL));
    CHECK(MayRecruit(true, true, true, Tier::GOOD));
    CHECK(MayRecruit(true, true, false, Tier::CASUAL));
    CHECK(MayRecruit(false, true, true, Tier::CASUAL));
}

TEST(owner_group_roles_a_casual_member_steps_aside_for_a_player_but_a_leader_stays)
{
    using OwnerGroupRolePolicy::StepsAside;
    CHECK(StepsAside(true, true, false, true, Tier::CASUAL));
    CHECK(!StepsAside(true, false, false, true, Tier::CASUAL));  // no player in the party
    CHECK(!StepsAside(true, true, true, true, Tier::CASUAL));    // the leader cannot
    CHECK(!StepsAside(true, true, false, false, Tier::CASUAL));  // a damage dealer stays
    CHECK(!StepsAside(true, true, false, true, Tier::GOOD));
    CHECK(!StepsAside(false, true, false, true, Tier::CASUAL));  // switch off
}

TEST(skill_promotion_a_finished_run_counts_once_per_instance)
{
    CHECK(Policy::CountsRun(41, 0));
    CHECK(!Policy::CountsRun(41, 41));   // the same run seen again on the next tick
    CHECK(Policy::CountsRun(57, 41));    // a second run of the same group, a new instance
    CHECK(!Policy::CountsRun(0, 41));    // outside an instance: nothing to count
    CHECK(!Policy::CountsRun(0, 0));
}
