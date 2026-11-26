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
