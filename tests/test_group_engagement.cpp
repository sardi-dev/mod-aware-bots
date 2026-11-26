#include "TestHarness.h"
#include "GroupEngagementPolicy.h"

namespace
{
struct Member
{
    int id;
    Member* next;
};

bool Engaged(Member* group, int victim, int threat)
{
    return GroupEngagementPolicy::AnyMemberEngaged(group,
        [](Member* member) { return member->next; },
        [victim, threat](Member* member) { return member->id == victim || member->id == threat; });
}
}

TEST(group_engagement_ignores_npc_combat)
{
    Member second{2, nullptr};
    Member first{1, &second};
    CHECK(!Engaged(&first, 3, 3));
    CHECK(!Engaged(nullptr, 1, 1));
}

TEST(group_engagement_includes_victim_and_threat)
{
    Member second{2, nullptr};
    Member first{1, &second};
    CHECK(Engaged(&first, 2, 3));
    CHECK(Engaged(&first, 3, 1));
}
