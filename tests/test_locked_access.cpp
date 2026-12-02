/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "LockedAccess.h"

#include <thread>
#include <vector>

namespace
{
struct Counter
{
    int value = 0;
    int Read() const { return value; }
    void Add() { ++value; }
    template <class F> int Run(F run) { return run(); }
};

std::recursive_mutex gMutex;
Counter gCounter;

LockedAccess<Counter> Guarded() { return LockedAccess<Counter>(&gCounter, gMutex); }
}  // namespace

TEST(locked_access_releases_the_mutex_at_the_end_of_the_expression)
{
    gCounter.value = 0;
    Guarded()->Add();

    // A second thread can take the mutex at once, so the first expression let go of it.
    bool acquired = false;
    std::thread other([&] { acquired = gMutex.try_lock(); if (acquired) gMutex.unlock(); });
    other.join();
    CHECK(acquired);
    CHECK(gCounter.value == 1);
}

TEST(locked_access_holds_the_mutex_while_the_expression_runs)
{
    gCounter.value = 0;
    bool acquiredInside = true;
    // The callback runs inside the member call, so the temporary that holds the mutex is certainly alive.
    int const result = Guarded()->Run([&]
    {
        std::thread other([&] { acquiredInside = gMutex.try_lock(); if (acquiredInside) gMutex.unlock(); });
        other.join();
        return 1;
    });
    CHECK(result == 1);
    CHECK(!acquiredInside);
}

TEST(locked_access_allows_a_second_access_in_the_same_expression)
{
    gCounter.value = 5;
    // One thread asks twice in one expression (the dungeon lookup nests two calls): a plain mutex would deadlock.
    int const sum = Guarded()->Read() + Guarded()->Read();
    CHECK(sum == 10);
}

TEST(locked_access_keeps_two_threads_from_writing_together)
{
    gCounter.value = 0;
    int const perThread = 20000;
    std::vector<std::thread> threads;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&] { for (int i = 0; i < perThread; ++i) Guarded()->Add(); });
    for (std::thread& thread : threads)
        thread.join();

    CHECK(gCounter.value == 4 * perThread);
}
