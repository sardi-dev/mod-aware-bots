/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "SharedCreatorTable.h"

#include <set>
#include <string>

namespace
{
using Fn = int (*)(int);
using Table = SharedCreators::Table<Fn>;

int Double(int x) { return x * 2; }
int Triple(int x) { return x * 3; }
int Negate(int x) { return -x; }

// Two context classes the way the bots' contexts look: the constructor fills the table.
struct ContextA
{
    Table creators;
    ContextA()
    {
        creators["double"] = &Double;
        creators["triple"] = &Triple;
    }
};

struct ContextB
{
    Table creators;
    ContextB() { creators["negate"] = &Negate; }
};
}  // namespace

TEST(shared_table_reads_like_a_map_before_it_is_shared)
{
    ContextA a;
    CHECK(a.creators.size() == 2);
    CHECK(a.creators.find("double") != a.creators.end());
    CHECK(a.creators.find("double")->second(4) == 8);
    CHECK(a.creators.find("missing") == a.creators.end());
    CHECK(a.creators.count("triple") == 1);
    CHECK(!a.creators.IsShared());
}

TEST(shared_table_gives_every_instance_of_a_class_the_same_entries)
{
    ContextA first;
    ContextA second;
    first.creators.Share(typeid(ContextA));
    second.creators.Share(typeid(ContextA));

    CHECK(first.creators.IsShared());
    CHECK(second.creators.IsShared());
    CHECK(first.creators.size() == 2);
    CHECK(second.creators.find("triple")->second(3) == 9);
    // One table for both: the iterators point into the same map.
    CHECK(&*first.creators.find("double") == &*second.creators.find("double"));
}

TEST(shared_table_keeps_the_classes_apart)
{
    ContextA a;
    ContextB b;
    a.creators.Share(typeid(ContextA));
    b.creators.Share(typeid(ContextB));

    CHECK(a.creators.count("negate") == 0);
    CHECK(b.creators.count("double") == 0);
    CHECK(b.creators.find("negate")->second(5) == -5);
}

TEST(shared_table_write_after_sharing_changes_only_that_instance)
{
    ContextA first;
    ContextA second;
    first.creators.Share(typeid(ContextA));
    second.creators.Share(typeid(ContextA));

    first.creators["extra"] = &Negate;

    CHECK(!first.creators.IsShared());
    CHECK(first.creators.size() == 3);
    CHECK(first.creators.find("extra")->second(2) == -2);
    CHECK(second.creators.IsShared());
    CHECK(second.creators.size() == 2);
    CHECK(second.creators.count("extra") == 0);

    ContextA third;
    third.creators.Share(typeid(ContextA));
    CHECK(third.creators.count("extra") == 0);
}

TEST(shared_table_empty_table_stays_private)
{
    Table empty;
    empty.Share(typeid(Table));
    CHECK(!empty.IsShared());
    CHECK(empty.empty());
    empty["late"] = &Double;
    CHECK(empty.size() == 1);
}

TEST(shared_table_merge_adopts_one_shared_table_and_copies_more)
{
    ContextA a;
    ContextB b;
    a.creators.Share(typeid(ContextA));
    b.creators.Share(typeid(ContextB));

    Table merged;
    merged.Merge(a.creators);
    CHECK(merged.IsShared());
    CHECK(merged.size() == 2);

    merged.Merge(b.creators);
    CHECK(!merged.IsShared());
    CHECK(merged.size() == 3);
    CHECK(merged.find("negate")->second(1) == -1);
    // The class tables were not touched by the merge.
    CHECK(a.creators.size() == 2);
    CHECK(a.creators.count("negate") == 0);
}

TEST(shared_table_merge_lets_a_later_table_override_an_earlier_one)
{
    ContextA a;
    a.creators.Share(typeid(ContextA));

    Table other;
    other["double"] = &Negate;

    Table merged;
    merged.Merge(a.creators);
    merged.Merge(other);
    CHECK(merged.find("double")->second(7) == -7);
    CHECK(a.creators.find("double")->second(7) == 14);
}

TEST(shared_table_clear_drops_the_shared_table_only_for_this_instance)
{
    ContextA first;
    ContextA second;
    first.creators.Share(typeid(ContextA));
    second.creators.Share(typeid(ContextA));

    first.creators.clear();
    CHECK(first.creators.empty());
    CHECK(second.creators.size() == 2);
}

TEST(shared_table_supports_lists_every_name)
{
    ContextA a;
    a.creators.Share(typeid(ContextA));
    std::set<std::string> names;
    for (auto const& entry : a.creators)
        names.insert(entry.first);

    CHECK(names.size() == 2);
    CHECK(names.count("double") == 1);
    CHECK(names.count("triple") == 1);
}
