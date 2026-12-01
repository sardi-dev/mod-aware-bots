#include "TestHarness.h"
#include "FarTripBook.h"

using namespace FarTripBook;

namespace
{
Key Spawn(uint32_t id, bool gameObject = false)
{
    Key k;
    k.spawnId = id;
    k.gameObject = gameObject;
    return k;
}
constexpr uint32_t T0 = 1000000;
}  // namespace

TEST(far_trip_book_closes_an_ender_after_three_unreachable_trips)
{
    Book book;
    Key const thassarian = Spawn(77);
    CHECK(!book.Closed(T0, thassarian));
    CHECK(!book.NoteFailure(T0, thassarian));
    CHECK(!book.NoteFailure(T0 + 60000, thassarian));
    CHECK(!book.Closed(T0 + 120000, thassarian));
    CHECK(book.NoteFailure(T0 + 120000, thassarian));
    CHECK(book.Closed(T0 + 120001, thassarian));
    // Another spawn of the same entry, and a game object with the same id, stay open.
    CHECK(!book.Closed(T0 + 120001, Spawn(78)));
    CHECK(!book.Closed(T0 + 120001, Spawn(77, true)));
}

TEST(far_trip_book_a_far_hand_in_clears_the_count)
{
    Book book;
    Key const ender = Spawn(5);
    book.NoteFailure(T0, ender);
    book.NoteFailure(T0 + 1000, ender);
    book.NoteSuccess(ender);
    CHECK(book.Fails(ender) == 0);
    CHECK(!book.NoteFailure(T0 + 2000, ender));
    CHECK(!book.Closed(T0 + 3000, ender));
    // A success also reopens a closed ender (a bot that started before the closure arrived).
    book.NoteFailure(T0 + 4000, ender);
    CHECK(book.NoteFailure(T0 + 5000, ender));
    CHECK(book.Closed(T0 + 6000, ender));
    book.NoteSuccess(ender);
    CHECK(!book.Closed(T0 + 6000, ender));
}

TEST(far_trip_book_reopens_after_three_hours_and_one_failure_closes_again)
{
    Book book;
    Key const ender = Spawn(9);
    for (uint32_t i = 0; i < FAIL_LIMIT; ++i)
        book.NoteFailure(T0 + i, ender);
    CHECK(book.Closed(T0 + CLOSE_MS - 1, ender));
    CHECK(!book.Closed(T0 + 2 + CLOSE_MS, ender));
    // The try after the closure fails: closed again at once, not after three more.
    CHECK(book.NoteFailure(T0 + CLOSE_MS + 10000, ender));
    CHECK(book.Closed(T0 + CLOSE_MS + 10001, ender));
    // The try succeeds instead: the count starts over.
    Book other;
    for (uint32_t i = 0; i < FAIL_LIMIT; ++i)
        other.NoteFailure(T0 + i, ender);
    other.NoteSuccess(ender);
    CHECK(!other.NoteFailure(T0 + CLOSE_MS + 10000, ender));
}

TEST(far_trip_book_a_trip_that_ends_during_the_closure_does_not_extend_it)
{
    Book book;
    Key const ender = Spawn(3);
    for (uint32_t i = 0; i < FAIL_LIMIT; ++i)
        book.NoteFailure(T0, ender);
    CHECK(!book.NoteFailure(T0 + CLOSE_MS - 1000, ender));
    CHECK(!book.Closed(T0 + CLOSE_MS + 1, ender));
}

TEST(far_trip_book_old_failures_do_not_add_up)
{
    Book book;
    Key const ender = Spawn(4);
    book.NoteFailure(T0, ender);
    book.NoteFailure(T0 + 1000, ender);
    // The third one comes after the window: it is the first of a new count.
    CHECK(!book.NoteFailure(T0 + CLOSE_MS + 5000, ender));
    CHECK(book.Fails(ender) == 1);
}

TEST(far_trip_book_the_millisecond_clock_wraps)
{
    Book book;
    Key const ender = Spawn(6);
    uint32_t const t = 0xFFFFF000u;
    for (uint32_t i = 0; i < FAIL_LIMIT; ++i)
        book.NoteFailure(t + i, ender);
    CHECK(book.Closed(t + 100000, ender));
    CHECK(!book.Closed(uint32_t(t + CLOSE_MS + 100), ender));
}

TEST(far_trip_book_is_bounded)
{
    Book book;
    for (uint32_t i = 0; i < MAX_ENTRIES + 50; ++i)
        book.NoteFailure(T0 + i, Spawn(i + 1));
    CHECK(book.Size() <= MAX_ENTRIES);
    // The newest entry is kept.
    CHECK(book.Fails(Spawn(MAX_ENTRIES + 50)) == 1);
}

TEST(far_trip_book_counts_only_reasons_that_mean_the_road_failed)
{
    CHECK(CountsAsUnreachable("stuck on the way"));
    CHECK(CountsAsUnreachable("stood still"));
    CHECK(CountsAsUnreachable("the walk to the transport stalled"));
    CHECK(CountsAsUnreachable("waiting for the transport timed out"));
    CHECK(CountsAsUnreachable("no route to the ender's continent"));
    CHECK(!CountsAsUnreachable("out of time"));
    CHECK(!CountsAsUnreachable("ender not found at the spawn"));
    CHECK(!CountsAsUnreachable("left the ender's map"));
    CHECK(!CountsAsUnreachable(nullptr));
}
