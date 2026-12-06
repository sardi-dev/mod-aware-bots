#include "TestHarness.h"
#include "QuestBacklogPolicy.h"
#include "QuestHandInPolicy.h"

using namespace QuestBacklogPolicy;

namespace
{
constexpr uint32_t NOW = 1'800'000'000;

QuestHandInPolicy::Candidate Quest(uint32_t id, float dist, bool gear)
{
    QuestHandInPolicy::Candidate candidate;
    candidate.questId = id;
    candidate.dist = dist;
    candidate.gearReward = gear;
    return candidate;
}
}  // namespace

TEST(quest_backlog_age_is_zero_without_a_stamp_or_from_the_future)
{
    CHECK(Age(0, NOW) == 0);
    CHECK(Age(NOW + 5, NOW) == 0);
    CHECK(Age(NOW - 90, NOW) == 90);
}

TEST(quest_backlog_flight_wait_ends_after_the_cap)
{
    CHECK(!FlightWaitOver(NOW - 23 * SECONDS_PER_HOUR, NOW, 24));
    CHECK(FlightWaitOver(NOW - 24 * SECONDS_PER_HOUR, NOW, 24));
    CHECK(FlightWaitOver(NOW - 100 * SECONDS_PER_HOUR, NOW, 24));
}

TEST(quest_backlog_flight_wait_keeps_waiting_with_no_cap_or_no_stamp)
{
    CHECK(!FlightWaitOver(NOW - 500 * SECONDS_PER_HOUR, NOW, 0));
    CHECK(!FlightWaitOver(0, NOW, 24));
}

TEST(quest_backlog_abandons_a_far_quest_after_three_days)
{
    StaleFacts facts;
    facts.now = NOW;
    facts.enderFar = true;
    facts.since = NOW - 3 * SECONDS_PER_DAY + 1;
    CHECK(!AbandonStale(facts, DEFAULT_ABANDON_DAYS));
    facts.since = NOW - 3 * SECONDS_PER_DAY;
    CHECK(AbandonStale(facts, DEFAULT_ABANDON_DAYS));
}

TEST(quest_backlog_keeps_a_near_unknown_or_class_quest)
{
    StaleFacts facts;
    facts.now = NOW;
    facts.since = NOW - 30 * SECONDS_PER_DAY;

    // The ender is in reach: the trip may still succeed.
    facts.enderFar = false;
    CHECK(!AbandonStale(facts, DEFAULT_ABANDON_DAYS));

    // A class or profession quest is never dropped by this rule.
    facts.enderFar = true;
    facts.exempt = true;
    CHECK(!AbandonStale(facts, DEFAULT_ABANDON_DAYS));

    // No stamp yet, or the rule switched off with 0 days.
    facts.exempt = false;
    facts.since = 0;
    CHECK(!AbandonStale(facts, DEFAULT_ABANDON_DAYS));
    facts.since = NOW - 30 * SECONDS_PER_DAY;
    CHECK(!AbandonStale(facts, 0));
    CHECK(AbandonStale(facts, DEFAULT_ABANDON_DAYS));
}

TEST(quest_backlog_gear_reward_halves_the_distance_of_the_pick)
{
    // 1,800 yd with a gear reward (900 effective) beats a plain quest 1,000 yd away.
    std::vector<QuestHandInPolicy::Candidate> candidates = { Quest(1, 1000.0f, false), Quest(2, 1800.0f, true) };
    CHECK(QuestHandInPolicy::PickCandidate(candidates) == 1);

    // A plain hand-in next door still goes before a gear quest far off.
    candidates = { Quest(1, 200.0f, false), Quest(2, 1800.0f, true) };
    CHECK(QuestHandInPolicy::PickCandidate(candidates) == 0);

    // Past twice the distance the reward does not make up for the walk.
    candidates = { Quest(1, 1000.0f, false), Quest(2, 2100.0f, true) };
    CHECK(QuestHandInPolicy::PickCandidate(candidates) == 0);
}

TEST(quest_backlog_pick_without_gear_rewards_is_the_old_nearest_first)
{
    std::vector<QuestHandInPolicy::Candidate> candidates = { Quest(9, 500.0f, false), Quest(4, 500.0f, false),
                                                              Quest(7, 800.0f, false) };
    CHECK(QuestHandInPolicy::PickCandidate(candidates) == 1);
    CHECK(QuestHandInPolicy::PickCandidate({}) == -1);
}
