#include "DeathGuardPolicy.h"
#include "TestHarness.h"

TEST(death_guard_sickness_requires_switch_random_bot_and_aura)
{
    using DeathGuardPolicy::SicknessErrands;
    CHECK(SicknessErrands(true, true, true));
    CHECK(!SicknessErrands(false, true, true));
    CHECK(!SicknessErrands(true, false, true));
    CHECK(!SicknessErrands(true, true, false));
}

TEST(death_guard_window_and_zones)
{
    using namespace DeathGuardPolicy;
    History history;
    Death result;
    Append(history, {100, 12, 10});
    Append(history, {200, 13, 20});
    Append(history, {550, 12, 11});
    Append(history, {1000, 12, 12});
    CHECK(FindLoop(history, 1000, 3, 15, result));
    CHECK(result.zone == 12);
    CHECK(result.quest == 12);
    CHECK(!FindLoop(history, 1001, 3, 15, result));
    CHECK(!FindLoop(history, 1000, 0, 15, result));
    CHECK(!FindLoop(history, 1000, 3, 0, result));
    CHECK(!FindLoop(history, 99, 3, 15, result));
}

TEST(death_guard_ring_overwrites_oldest_and_clear_consumes)
{
    using namespace DeathGuardPolicy;
    History history;
    Death result;
    Append(history, {1, 7, 1});
    for (std::size_t i = 0; i < HISTORY_CAPACITY; ++i)
        Append(history, {uint64_t(2 + i), 8, uint32_t(i)});
    CHECK(history.count == HISTORY_CAPACITY);
    CHECK(FindLoop(history, 20, 1, 1, result));
    CHECK(result.zone == 8);
    CHECK(FindLoop(history, 20, HISTORY_CAPACITY, 1, result));
    history = History{};
    CHECK(!FindLoop(history, 20, 1, 1, result));
}

TEST(death_guard_avoid_expires_at_deadline)
{
    using DeathGuardPolicy::Avoided;
    CHECK(Avoided(12, 12, 200, 199));
    CHECK(!Avoided(12, 12, 200, 200));
    CHECK(!Avoided(13, 12, 200, 199));
    CHECK(!Avoided(0, 0, 200, 199));
}
