#include "QuestHandInFlightPolicy.h"
#include "TestHarness.h"
using namespace QuestHandInFlightPolicy;

TEST(hand_in_flight_selects_known_affordable_route)
{
    std::vector<Node> nodes = {{1, 20, 1100}, {2, 40, 700}, {3, -1, 100}, {4, -1, 50}};
    std::vector<Edge> edges = {{1, 2, 10}, {2, 3, 20}, {1, 3, 50}, {3, 4, 100}, {3, 99, 1}};
    auto d = Decide(true, true, 1000, 800, 300, Walk::Complete, 40, nodes, edges);
    CHECK(d.action == Action::Fly); CHECK(d.path.size() == 3); CHECK(d.path[0] == 1);
    CHECK(d.path[2] == 3); CHECK(d.fare == 30); CHECK(d.score == 900);
    CHECK(Decide(true, true, 1000, 800, 300, Walk::Complete, 9, nodes, edges).reason == Reason::Unaffordable);
    CHECK(Decide(false, true, 1000, 800, 300, Walk::Incomplete, 40, nodes, edges).reason == Reason::Disabled);
    CHECK(Decide(true, false, 1000, 800, 300, Walk::Incomplete, 40, nodes, edges).reason == Reason::DifferentMap);
}
TEST(hand_in_flight_threshold_and_no_walk)
{
    std::vector<Node> nodes = {{1, 300, 700}, {2, -1, 100}};
    std::vector<Edge> edges = {{1, 2, 5}};
    CHECK(Decide(true, true, 799, 800, 300, Walk::Complete, 5, nodes, edges).action == Action::Walk);
    CHECK(Decide(true, true, 800, 800, 300, Walk::Complete, 5, nodes, edges).action == Action::Fly);
    CHECK(Decide(true, true, 700, 800, 300, Walk::Incomplete, 5, nodes, edges).action == Action::Fly);
    // No usable master within the walk limit: walk the partial path instead of giving up (BT-967).
    CHECK(Decide(true, true, 700, 800, 299, Walk::Incomplete, 5, nodes, edges).action == Action::Walk);
    CHECK(Decide(true, true, 700, 800, 299, Walk::Unknown, 5, nodes, edges).action == Action::Walk);
    CHECK(Decide(true, true, 200, 0, 300, Walk::Complete, 5, {{1, 2, 200}, {2, -1, 101}}, edges).action == Action::Walk);
}
TEST(hand_in_flight_requires_distinct_reachable_known_nodes)
{
    std::vector<Node> nodes = {{1, 10, 900}, {2, 20, 100}, {3, -1, 50}};
    auto noRoute = Decide(true, true, 1000, 800, 300, Walk::Incomplete, 100, nodes, {});
    CHECK(noRoute.action == Action::Walk); CHECK(noRoute.reason == Reason::NoRoute);
    CHECK(Decide(true, true, 1000, 800, 300, Walk::Complete, 100, nodes, {{1, 2, 0}}).action == Action::Walk);
    CHECK(Decide(true, true, 1000, 800, 300, Walk::Unknown, 100, nodes, {}).action == Action::Walk);
    std::vector<Edge> edges = {{2, 3, 1}, {1, 99, 1}, {99, 3, 1}};
    CHECK(Decide(true, true, 1000, 800, 300, Walk::Complete, 100, nodes, edges).reason == Reason::NoRoute);
    edges.push_back({1, 2, 7});
    auto d = Decide(true, true, 1000, 800, 300, Walk::Incomplete, 8, nodes, edges);
    CHECK(d.action == Action::Fly); CHECK(d.path.size() == 3); CHECK(d.fare == 8);
    // Unaffordable with an incomplete walk: walk it (the stuck machinery judges), do not fail the trip.
    CHECK(Decide(true, true, 1000, 800, 300, Walk::Incomplete, 6, nodes, edges).action == Action::Walk);
}
