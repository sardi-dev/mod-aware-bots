
#include <functional>
#include <set>

#include "TestHarness.h"
#include "FarTripFlightPolicy.h"

using namespace FarTripFlightPolicy;

namespace
{
// A little continent: nodes 1 (west town), 2 (middle), 3 (east town), 4 (far north, a separate network).
std::vector<Node> Continent()
{
    return {{1, 0.0f, 0.0f}, {2, 3000.0f, 0.0f}, {3, 6000.0f, 0.0f}, {4, 0.0f, 9000.0f}};
}

std::vector<uint32_t> const NO_NEIGHBOURS;

std::vector<uint32_t> const& Links(uint32_t id)
{
    static std::vector<uint32_t> const one = {2};
    static std::vector<uint32_t> const two = {1, 3};
    static std::vector<uint32_t> const three = {2};
    switch (id)
    {
        case 1: return one;
        case 2: return two;
        case 3: return three;
        default: return NO_NEIGHBOURS;
    }
}

bool Covered(std::set<uint32_t> const& knownNodes, float botX, float botY, float enderX, float enderY)
{
    return SameMapCovered(Continent(), botX, botY, enderX, enderY, [&](uint32_t id) { return knownNodes.count(id) != 0; },
                          [](uint32_t id) -> std::vector<uint32_t> const& { return Links(id); });
}
}  // namespace

TEST(far_trip_flight_covered_when_the_bot_starts_at_a_known_node_and_the_ender_has_one)
{
    // The bot stands by node 1, the ender by node 3, all three nodes known.
    CHECK(Covered({1, 2, 3}, 100.0f, 50.0f, 6100.0f, 0.0f));
}

TEST(far_trip_flight_not_covered_without_a_known_node_near_the_ender)
{
    CHECK(!Covered({1, 2}, 100.0f, 0.0f, 6100.0f, 0.0f));
    // The node is known but 600 yd from the ender, which is "a few hundred" too many.
    CHECK(!Covered({1, 2, 3}, 100.0f, 0.0f, 6600.0f, 0.0f));
}

TEST(far_trip_flight_not_covered_without_a_known_node_near_the_bot)
{
    // Only the ender's node is known: no start, even though the ender's node is a goal.
    CHECK(!Covered({3}, 100.0f, 0.0f, 6100.0f, 0.0f));
    // Node 1 is known but 5,000 yd behind a bot that stands by the unknown node 4's region: no start.
    CHECK(!Covered({1, 2, 3}, 100.0f, 9000.0f, 6100.0f, 0.0f));
    CHECK(!Covered({}, 100.0f, 0.0f, 6100.0f, 0.0f));
}

TEST(far_trip_flight_a_gap_in_the_known_chain_is_not_covered)
{
    // Node 2 is unknown: 1 and 3 are known but no known hop joins them.
    CHECK(!Covered({1, 3}, 100.0f, 0.0f, 6100.0f, 0.0f));
}

TEST(far_trip_flight_a_node_on_the_way_is_a_start)
{
    // 2,000 yd from the bot, but on the straight line to the ender.
    Node const onTheLine{5, 1800.0f, 0.0f};
    CHECK(CanStartFrom(onTheLine, -200.0f, 0.0f, 6100.0f, 0.0f));
    // The same node 2,200 yd away: the walk to it is a far trip of its own.
    CHECK(!CanStartFrom(onTheLine, -400.0f, 0.0f, 6100.0f, 0.0f));
    // A node near the bot is always a start.
    CHECK(CanStartFrom(onTheLine, 1000.0f, 900.0f, 6100.0f, 0.0f));
    // A node off the line (a detour of 800 yd) is not on the way.
    Node const aside{9, 1000.0f, 1400.0f};
    CHECK(!CanStartFrom(aside, -200.0f, 0.0f, 6100.0f, 0.0f));
    // A node behind the bot is not on the way.
    Node const behind{8, -1900.0f, 0.0f};
    CHECK(!CanStartFrom(behind, 100.0f, 0.0f, 6100.0f, 0.0f));
}

TEST(far_trip_flight_a_start_node_that_is_also_the_ender_node_is_covered)
{
    CHECK(Covered({3}, 5500.0f, 0.0f, 6100.0f, 0.0f));
}

TEST(far_trip_flight_ender_node_known_is_the_cross_continent_test)
{
    auto known = [](uint32_t id) { return id == 3; };
    CHECK(EnderNodeKnown(Continent(), 6100.0f, 100.0f, known));
    CHECK(!EnderNodeKnown(Continent(), 4000.0f, 0.0f, known));
    CHECK(!EnderNodeKnown(std::vector<Node>(), 6100.0f, 100.0f, known));
}

TEST(far_trip_flight_waits_only_when_on_far_and_not_covered)
{
    bool asked = false;
    auto uncovered = [&asked] { asked = true; return false; };
    auto covered = [] { return true; };
    CHECK(WaitsForFlightPath(true, 3100.0f, false, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(asked);
    CHECK(WaitsForFlightPath(true, -1.0f, true, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(!WaitsForFlightPath(true, 3100.0f, false, 5, FarHandInPolicy::FAR_YARDS, covered));
    CHECK(!WaitsForFlightPath(true, -1.0f, true, 5, FarHandInPolicy::FAR_YARDS, covered));
}

TEST(far_trip_flight_off_switch_and_near_trips_keep_todays_behaviour)
{
    bool asked = false;
    auto uncovered = [&asked] { asked = true; return false; };
    CHECK(!WaitsForFlightPath(false, 9000.0f, false, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(!WaitsForFlightPath(false, -1.0f, true, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(!WaitsForFlightPath(true, 1999.0f, false, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(!WaitsForFlightPath(true, 400.0f, false, 5, FarHandInPolicy::FAR_YARDS, uncovered));
    // The flight network is not walked for a trip that does not wait anyway.
    CHECK(!asked);
}

TEST(far_trip_flight_memo_keeps_an_answer_for_five_minutes_and_a_short_walk)
{
    std::unordered_map<uint64_t, Memo> memos;
    uint32_t calls = 0;
    auto compute = [&calls] { ++calls; return calls > 1; };
    CHECK(!CoveredMemo(memos, 1000, 0, 100.0f, 100.0f, 0, 6100.0f, 0.0f, compute));
    CHECK(calls == 1);
    // Asked again at once and after a short walk: the first answer.
    CHECK(!CoveredMemo(memos, 2000, 0, 150.0f, 100.0f, 0, 6100.0f, 0.0f, compute));
    CHECK(calls == 1);
    // A long walk, or the memo's age, asks again.
    CHECK(CoveredMemo(memos, 3000, 0, 900.0f, 100.0f, 0, 6100.0f, 0.0f, compute));
    CHECK(calls == 2);
    CHECK(CoveredMemo(memos, 3000 + MEMO_MS + 1, 0, 900.0f, 100.0f, 0, 6100.0f, 0.0f, compute));
    CHECK(calls == 3);
}

TEST(far_trip_flight_memo_is_per_ender_spot_and_per_map)
{
    std::unordered_map<uint64_t, Memo> memos;
    uint32_t calls = 0;
    auto compute = [&calls] { ++calls; return true; };
    CoveredMemo(memos, 1000, 0, 0.0f, 0.0f, 1, 100.0f, 100.0f, compute);
    CoveredMemo(memos, 1000, 0, 0.0f, 0.0f, 1, 900.0f, 100.0f, compute);
    CoveredMemo(memos, 1000, 0, 0.0f, 0.0f, 530, 100.0f, 100.0f, compute);
    CHECK(calls == 3);
    CoveredMemo(memos, 1000, 0, 0.0f, 0.0f, 1, 100.0f, 100.0f, compute);
    CHECK(calls == 3);
    // The bot on another continent (a boat ride later) asks again.
    CoveredMemo(memos, 1000, 530, 0.0f, 0.0f, 1, 100.0f, 100.0f, compute);
    CHECK(calls == 4);
}

TEST(far_trip_flight_memo_stays_small)
{
    std::unordered_map<uint64_t, Memo> memos;
    for (uint32_t i = 0; i < 3 * MEMO_MAX_ENTRIES; ++i)
        CoveredMemo(memos, 1000, 0, 0.0f, 0.0f, 1, float(i * 10), 0.0f, [] { return true; });
    CHECK(memos.size() <= MEMO_MAX_ENTRIES);
}

TEST(far_trip_flight_the_log_gap_is_the_far_hand_in_one)
{
    CHECK(FarHandInPolicy::DeferLogDue(0, 5000));
    CHECK(!FarHandInPolicy::DeferLogDue(1000, 1000 + FarHandInPolicy::DEFER_LOG_GAP_MS - 1));
    CHECK(FarHandInPolicy::DeferLogDue(1000, 1000 + FarHandInPolicy::DEFER_LOG_GAP_MS));
}

TEST(far_trip_flight_policy_full_log_tries_the_trip)
{
    bool asked = false;
    auto uncovered = [&] { asked = true; return false; };
    CHECK(WaitsForFlightPath(true, 3100.0f, false, FarHandInPolicy::FULL_LOG_QUESTS - 1, FarHandInPolicy::FAR_YARDS, uncovered));
    asked = false;
    CHECK(!WaitsForFlightPath(true, 3100.0f, false, FarHandInPolicy::FULL_LOG_QUESTS, FarHandInPolicy::FAR_YARDS, uncovered));
    CHECK(!asked);
}
