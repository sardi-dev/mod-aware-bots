/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "BoundedCache.h"

#include <cstdint>
#include <thread>
#include <vector>

TEST(bounded_cache_asks_the_loader_once_per_key)
{
    BoundedCache<uint32_t, uint32_t, 8> cache;
    int loads = 0;
    auto const load = [&loads] { ++loads; return 77u; };

    CHECK(cache.GetOrLoad(5, load) == 77u);
    CHECK(cache.GetOrLoad(5, load) == 77u);
    CHECK(loads == 1);
}

TEST(bounded_cache_does_not_keep_a_missing_answer)
{
    BoundedCache<uint32_t, uint32_t, 8> cache;
    int loads = 0;
    auto const load = [&loads] { ++loads; return 0u; };

    CHECK(cache.GetOrLoad(5, load) == 0u);
    CHECK(cache.GetOrLoad(5, load) == 0u);
    CHECK(loads == 2);
    CHECK(cache.Size() == 0);
}

TEST(bounded_cache_starts_over_at_its_limit)
{
    BoundedCache<uint32_t, uint32_t, 4> cache;
    for (uint32_t key = 1; key <= 4; ++key)
        cache.GetOrLoad(key, [key] { return key * 10; });
    CHECK(cache.Size() == 4);

    // The fifth key finds the cache full: it is emptied and holds only the new answer.
    CHECK(cache.GetOrLoad(5, [] { return 50u; }) == 50u);
    CHECK(cache.Size() == 1);
}

TEST(bounded_cache_answers_from_two_threads)
{
    BoundedCache<uint32_t, uint32_t, 1024> cache;
    std::vector<std::thread> threads;
    bool wrong = false;
    for (int t = 0; t < 4; ++t)
        threads.emplace_back([&cache, &wrong]
        {
            for (uint32_t key = 1; key <= 500; ++key)
                if (cache.GetOrLoad(key, [key] { return key + 1; }) != key + 1)
                    wrong = true;
        });
    for (std::thread& thread : threads)
        thread.join();

    CHECK(!wrong);
    CHECK(cache.Size() == 500);
}

TEST(bounded_cache_loads_again_after_an_erase)
{
    BoundedCache<uint32_t, uint32_t, 8> cache;
    uint32_t answer = 10;
    auto const load = [&answer] { return answer; };

    CHECK(cache.GetOrLoad(5, load) == 10u);
    answer = 20;
    CHECK(cache.GetOrLoad(5, load) == 10u);
    cache.Erase(5);
    CHECK(cache.GetOrLoad(5, load) == 20u);
    cache.Erase(99);
    CHECK(cache.Size() == 1);
}

TEST(bounded_cache_does_not_keep_a_value_loaded_across_an_erase)
{
    BoundedCache<uint32_t, uint32_t, 8> cache;
    // The loader runs while another thread erases the key (here: from inside the loader).
    CHECK(cache.GetOrLoad(5, [&cache] { cache.Erase(5); return 10u; }) == 10u);
    CHECK(cache.Size() == 0);
    CHECK(cache.GetOrLoad(5, [] { return 20u; }) == 20u);
    CHECK(cache.Size() == 1);
}
