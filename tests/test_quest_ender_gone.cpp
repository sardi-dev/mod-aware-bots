#include "TestHarness.h"
#include "QuestEnderGonePolicy.h"
#include "QuestRetryPolicy.h"

// BT-931: a completed quest whose hand-in point shows no ender is abandoned after three visits (Gilneas 14098).

TEST(quest_ender_gone_three_empty_visits_abandon_the_quest)
{
    QuestRetryPolicy::Failure failure;
    CHECK(!QuestEnderGonePolicy::NoteEmptyVisit(failure.noEnderVisits, false));
    CHECK(!QuestEnderGonePolicy::NoteEmptyVisit(failure.noEnderVisits, false));
    CHECK(QuestEnderGonePolicy::NoteEmptyVisit(failure.noEnderVisits, false));
    CHECK(failure.noEnderVisits == QuestEnderGonePolicy::VISITS_TO_ABANDON);
}

TEST(quest_ender_gone_a_visit_counts_only_at_the_point_with_no_ender_in_sight)
{
    // Celanda on the 14098 point (-1438,1401): on it, Prince Liam's spawn right there in phase 170, not in sight.
    CHECK(QuestEnderGonePolicy::EmptyVisit(true, 0.5f, true, false));
    // The ender is in sight: the hand-in just did not happen yet.
    CHECK(!QuestEnderGonePolicy::EmptyVisit(true, 0.5f, true, true));
    // Far from the point (the walk never got there, the ender may simply be far): never counts.
    CHECK(!QuestEnderGonePolicy::EmptyVisit(true, 40.0f, true, false));
    CHECK(!QuestEnderGonePolicy::EmptyVisit(true, -1.0f, true, false));
    // Not complete: the objective walk has its own rules.
    CHECK(!QuestEnderGonePolicy::EmptyVisit(false, 0.5f, true, false));
}

TEST(quest_ender_gone_a_point_with_no_ender_spawn_near_never_counts)
{
    // Build 81 review: a random point of a big or offset completion area, the ender's spawn elsewhere (or a patrol).
    CHECK(!QuestEnderGonePolicy::EmptyVisit(true, 0.5f, false, false));
    CHECK(QuestEnderGonePolicy::SPAWN_NEAR_YARDS <= QuestEnderGonePolicy::ENDER_SIGHT_YARDS);
}

TEST(quest_ender_gone_an_abandoned_quest_is_held_for_a_day)
{
    // Build 81 review: the giver in sight must not hand the quest out again at once.
    QuestRetryPolicy::Failure failure;
    CHECK(!QuestEnderGonePolicy::Gone(failure.goneAtMs, 5000));
    uint32_t const at = 1000000;
    failure.goneAtMs = QuestEnderGonePolicy::GoneStamp(at);
    CHECK(QuestEnderGonePolicy::Gone(failure.goneAtMs, at + 1));
    CHECK(QuestEnderGonePolicy::Gone(failure.goneAtMs, at + QuestEnderGonePolicy::GONE_HOLD_MS - 1));
    CHECK(!QuestEnderGonePolicy::Gone(failure.goneAtMs, at + QuestEnderGonePolicy::GONE_HOLD_MS));
    // The clock wraps after 49 days: the hold still reads from the stamp.
    uint32_t const late = 0xFFFFFF00u;
    CHECK(QuestEnderGonePolicy::Gone(QuestEnderGonePolicy::GoneStamp(late), late + 60000));
    CHECK(QuestEnderGonePolicy::GoneStamp(0) == 1);
}

TEST(quest_ender_gone_class_and_profession_quests_are_kept)
{
    CHECK(QuestEnderGonePolicy::Exempt(0x8, 0));
    CHECK(QuestEnderGonePolicy::Exempt(0, 171));
    CHECK(!QuestEnderGonePolicy::Exempt(0, 0));
    uint32_t visits = 0;
    for (int i = 0; i < 5; ++i)
        CHECK(!QuestEnderGonePolicy::NoteEmptyVisit(visits, true));
    CHECK(visits == 0);
}

TEST(quest_ender_gone_a_hand_in_or_progress_clears_the_count)
{
    QuestRetryPolicy::Book book;
    QuestEnderGonePolicy::NoteEmptyVisit(book[14098].noEnderVisits, false);
    QuestEnderGonePolicy::NoteEmptyVisit(book[14098].noEnderVisits, false);
    QuestRetryPolicy::OnQuestEvent(book, 14098, QuestRetryPolicy::QuestEvent::Rewarded);
    CHECK(!QuestEnderGonePolicy::NoteEmptyVisit(book[14098].noEnderVisits, false));
    CHECK(book[14098].noEnderVisits == 1);
}
