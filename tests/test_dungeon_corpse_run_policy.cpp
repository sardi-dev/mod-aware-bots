#include "TestHarness.h"
#include "DungeonCorpseRunPolicy.h"

TEST(dungeon_corpse_run_only_gives_up_after_a_long_stall)
{
    using namespace DungeonCorpseRunPolicy;
    CHECK(!Stalled(STALL_SECONDS - 1));
    CHECK(Stalled(STALL_SECONDS));
    CHECK(!MadeProgress(false, PROGRESS_YARDS - 1));
    CHECK(MadeProgress(false, PROGRESS_YARDS));
    CHECK(MadeProgress(true, 0));
}

TEST(dungeon_corpse_run_is_capped_even_while_moving)
{
    using namespace DungeonCorpseRunPolicy;
    CHECK(!Stalled(0, MAX_RUN_SECONDS - 1));
    CHECK(Stalled(0, MAX_RUN_SECONDS));
}

TEST(dungeon_corpse_run_gives_up_a_refused_or_missing_entrance)
{
    using namespace DungeonCorpseRunPolicy;
    CHECK(!EntranceRefused(MAX_ENTRANCE_TRIES - 1));
    CHECK(EntranceRefused(MAX_ENTRANCE_TRIES));
    CHECK(!NoRoute(NO_ROUTE_SECONDS - 1));
    CHECK(NoRoute(NO_ROUTE_SECONDS));
    // Far quicker than the stall rule, which waits for a ghost still on its way.
    CHECK(NO_ROUTE_SECONDS < STALL_SECONDS);
}
