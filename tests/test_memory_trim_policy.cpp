/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "MemoryTrimPolicy.h"

using namespace MemoryTrimPolicy;

TEST(memory_trim_waits_for_the_first_delay)
{
    Timer timer;
    CHECK(!Due(timer, 9 * MS_PER_MINUTE, 10, 30));
    CHECK(!Due(timer, 59 * 1000, 10, 30));
    CHECK(Due(timer, 1000, 10, 30));
}

TEST(memory_trim_repeats_at_the_interval)
{
    Timer timer;
    CHECK(Due(timer, 10 * MS_PER_MINUTE, 10, 30));
    CHECK(!Due(timer, 29 * MS_PER_MINUTE, 10, 30));
    CHECK(Due(timer, MS_PER_MINUTE, 10, 30));
    CHECK(!Due(timer, 5 * MS_PER_MINUTE, 10, 30));
}

TEST(memory_trim_interval_zero_trims_once)
{
    Timer timer;
    CHECK(Due(timer, 10 * MS_PER_MINUTE, 10, 0));
    CHECK(!Due(timer, 1000 * MS_PER_MINUTE, 10, 0));
}

TEST(memory_trim_first_zero_is_off)
{
    Timer timer;
    CHECK(!Due(timer, 1000 * MS_PER_MINUTE, 0, 30));
    CHECK(!timer.firstDone);
}

TEST(memory_trim_one_long_tick_gives_one_trim)
{
    // A stalled world tick of an hour is one trim, not a burst.
    Timer timer;
    CHECK(Due(timer, 60 * MS_PER_MINUTE, 10, 30));
    CHECK(!Due(timer, 50, 10, 30));
}

TEST(memory_trim_reads_the_resident_size)
{
    std::string const status = "Name:\tworldserver\nVmPeak:\t 5300000 kB\nVmRSS:\t 4816000 kB\nVmSwap:\t 91000 kB\n";
    CHECK(RssMiBFromStatus(status) == 4703);
    CHECK(RssMiBFromStatus("Name:\tworldserver\n") == 0);
    CHECK(RssMiBFromStatus("VmRSS: lots") == 0);
}

TEST(memory_trim_line_names_before_after_and_time)
{
    CHECK(Line(4816, 4402, 61) == "[MEM] malloc_trim: resident 4816 -> 4402 MiB (released 414 MiB) in 61 ms");
    CHECK(Line(4000, 4100, 5) == "[MEM] malloc_trim: resident 4000 -> 4100 MiB (released 0 MiB) in 5 ms");
}
