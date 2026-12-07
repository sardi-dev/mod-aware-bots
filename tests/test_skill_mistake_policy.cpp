/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#include "SkillMistakePolicy.h"
#include "TestHarness.h"

TEST(skill_interrupt_mistakes_are_stable_and_bounded)
{
    using namespace SkillMistakePolicy;
    unsigned good = 0, casual = 0, differences = 0;
    bool previous = false;
    for (std::uint64_t occurrence = 1; occurrence <= 50000; ++occurrence)
    {
        EpisodeKey const key = { 17, occurrence };
        bool const goodMiss = Miss(true, Tier::GOOD, Kind::INTERRUPT, key);
        bool const casualMiss = Miss(true, Tier::CASUAL, Kind::INTERRUPT, key);
        CHECK(goodMiss == Miss(true, Tier::GOOD, Kind::INTERRUPT, key));
        CHECK(casualMiss == Miss(true, Tier::CASUAL, Kind::INTERRUPT, key));
        CHECK(!Miss(true, Tier::EXPERT, Kind::INTERRUPT, key));
        CHECK(!Miss(false, Tier::GOOD, Kind::INTERRUPT, key));
        CHECK(!Miss(false, Tier::CASUAL, Kind::INTERRUPT, key));
        good += goodMiss;
        casual += casualMiss;
        if (occurrence > 1 && casualMiss != previous)
            ++differences;
        previous = casualMiss;
    }
    CHECK_NEAR(good / 500.0, 3.0, 0.4);
    CHECK_NEAR(casual / 500.0, 12.0, 0.6);
    CHECK(differences > 0);
}

#include "InterruptOccurrenceCache.h"

TEST(skill_interrupt_occurrences_are_shared_and_bounded)
{
    SkillMistakePolicy::InterruptOccurrenceCache cache(100);
    auto const first = cache.Observe(42, 123, 1000);
    CHECK(first != 0);
    CHECK(cache.Observe(42, 123, 1500) == first);
    cache.End(42, 123);
    auto const second = cache.Observe(42, 123, 1600);
    CHECK(second != first);
    cache.End(42, 123);
    CHECK(cache.Observe(42, 123, 1700) != second);
    cache.Clear();
    for (std::uint64_t caster = 1; caster <= cache.CAPACITY; ++caster)
        CHECK(cache.Observe(caster, 123, 2000) != 0);
    CHECK(cache.Observe(99, 123, 2000) == 0);
    CHECK(cache.Observe(99, 123, 12000) != 0);
}

TEST(interrupt_occurrence_new_cast_of_the_same_spell_is_a_new_occurrence)
{
    SkillMistakePolicy::InterruptOccurrenceCache cache;
    auto const first = cache.Observe(42, 123, 1000, 7001);
    CHECK(first != 0);
    CHECK(cache.Observe(42, 123, 1200, 7001) == first);   // the action sees the cast the trigger saw
    auto const second = cache.Observe(42, 123, 1400, 7002);
    CHECK(second != 0 && second != first);                 // the next cast is rolled again
    CHECK(cache.Observe(42, 123, 1500, 7002) == second);
}

TEST(interrupt_occurrence_a_reused_cast_address_after_a_gap_is_a_new_occurrence)
{
    SkillMistakePolicy::InterruptOccurrenceCache cache;
    auto const first = cache.Observe(42, 123, 1000, 7001);
    CHECK(cache.Observe(42, 123, 1000 + SkillMistakePolicy::InterruptOccurrenceCache::NEW_CAST_GAP_MS, 7001) == first);
    auto const second = cache.Observe(42, 123, 1000 + 2 * SkillMistakePolicy::InterruptOccurrenceCache::NEW_CAST_GAP_MS + 1, 7001);
    CHECK(second != 0 && second != first);
}
