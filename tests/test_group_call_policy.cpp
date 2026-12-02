/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "GroupCallPolicy.h"

#include <set>
#include <string>

using namespace GroupCallPolicy;

namespace
{
Facts Online()
{
    Facts facts;
    facts.found = true;
    facts.inWorld = true;
    return facts;
}

constexpr uint64_t GROUP_A = 0x1000;
constexpr uint64_t GROUP_B = 0x2000;
}  // namespace

TEST(group_call_map_thread_hands_over_with_two_map_threads)
{
    CHECK(MustQueue(false, 2));
    CHECK(MustQueue(false, 4));
}

TEST(group_call_world_thread_runs_its_own_call)
{
    CHECK(!MustQueue(true, 2));
    CHECK(!MustQueue(true, 1));
    CHECK(!MustQueue(true, 0));
}

TEST(group_call_one_map_thread_keeps_the_direct_path)
{
    // the world thread waits for the one map thread, so nothing else touches the group meanwhile
    CHECK(!MustQueue(false, 1));
    CHECK(!MustQueue(false, 0));
}

TEST(group_call_drops_when_the_bot_logged_out)
{
    Facts facts;
    CHECK(Decide(RulesFor(Kind::Leave), GROUP_A, facts) == Drop::Gone);
    CHECK(Decide(RulesFor(Kind::Accept), 0, facts) == Drop::Gone);
}

TEST(group_call_drops_when_the_bot_is_between_maps)
{
    Facts facts = Online();
    facts.inWorld = false;
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::NotInWorld);
}

TEST(group_call_leave_runs_from_the_group_it_asked_from)
{
    Facts facts = Online();
    facts.inGroup = true;
    facts.groupGuid = GROUP_A;
    CHECK(Decide(RulesFor(Kind::Leave), GROUP_A, facts) == Drop::None);
}

TEST(group_call_leave_does_not_pull_a_bot_out_of_a_new_group)
{
    Facts facts = Online();
    facts.inGroup = true;
    facts.groupGuid = GROUP_B;
    CHECK(Decide(RulesFor(Kind::Leave), GROUP_A, facts) == Drop::OtherGroup);
    CHECK(Decide(RulesFor(Kind::LeaveAfterMatch), GROUP_A, facts) == Drop::OtherGroup);
}

TEST(group_call_leave_of_a_bot_without_a_group_still_resets_it)
{
    // the old direct path made the same reset for a bot whose group had gone, so the queued call does too
    Facts facts = Online();
    CHECK(Decide(RulesFor(Kind::Leave), GROUP_A, facts) == Drop::None);
}

TEST(group_call_leave_in_a_fight_or_a_dungeon_is_allowed)
{
    // a bot kicked or leaving mid pull, and the finder leave inside a dungeon, are the cases the leave exists for
    Facts facts = Online();
    facts.inGroup = true;
    facts.groupGuid = GROUP_A;
    facts.inCombat = true;
    facts.inInstance = true;
    CHECK(Decide(RulesFor(Kind::Leave), GROUP_A, facts) == Drop::None);
}

TEST(group_call_accept_needs_the_invite_it_answers)
{
    Facts facts = Online();
    CHECK(Decide(RulesFor(Kind::Accept), 0, facts) == Drop::NoInvite);
    facts.hasInvite = true;
    CHECK(Decide(RulesFor(Kind::Accept), 0, facts) == Drop::None);
}

TEST(group_call_invite_only_needs_an_online_inviter)
{
    Facts facts = Online();
    facts.inGroup = true;
    facts.groupGuid = GROUP_B;
    facts.inCombat = true;
    CHECK(Decide(RulesFor(Kind::Invite), GROUP_A, facts) == Drop::None);
}

TEST(group_call_finder_leave_only_needs_an_online_bot)
{
    // the queued call reads the finder state again itself, as the battleground accept always did
    Facts facts = Online();
    facts.inGroup = true;
    facts.groupGuid = GROUP_B;
    facts.inCombat = true;
    CHECK(Decide(RulesFor(Kind::Finder), 0, facts) == Drop::None);
    CHECK(Decide(RulesFor(Kind::Finder), 0, Facts()) == Drop::Gone);
}

TEST(group_call_party_needs_a_free_leader)
{
    Facts facts = Online();
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::None);

    facts.inCombat = true;
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::InCombat);

    facts.inCombat = false;
    facts.inInstance = true;
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::InInstance);

    facts.inInstance = false;
    facts.inBattleground = true;
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::InBattleground);
}

TEST(group_call_every_drop_has_its_own_reason)
{
    std::set<std::string> reasons;
    for (Drop drop : { Drop::Gone, Drop::NotInWorld, Drop::NoInvite, Drop::OtherGroup, Drop::InCombat, Drop::InBattleground,
                       Drop::InInstance })
        reasons.insert(Describe(drop));
    CHECK(reasons.size() == 7);
    CHECK(std::string(Describe(Drop::None)) == "none");
}

TEST(group_call_a_pending_call_is_not_asked_twice)
{
    PendingSet pending;
    CHECK(pending.Reserve(42, Kind::Leave));
    CHECK(pending.Has(42, Kind::Leave));
    CHECK(!pending.Reserve(42, Kind::Leave));

    // another bot, and another call of the same bot, are separate
    CHECK(pending.Reserve(43, Kind::Leave));
    CHECK(pending.Reserve(42, Kind::Party));
    CHECK(pending.Reserve(42, Kind::Accept));
    CHECK(pending.Reserve(42, Kind::Finder));

    pending.Release(42, Kind::Leave);
    CHECK(!pending.Has(42, Kind::Leave));
    CHECK(pending.Reserve(42, Kind::Leave));
}

TEST(group_call_an_invite_is_held_back_per_invited_player)
{
    PendingSet pending;
    CHECK(pending.Reserve(42, Kind::Invite, 7));
    CHECK(!pending.Reserve(42, Kind::Invite, 7));
    CHECK(pending.Has(42, Kind::Invite, 7));
    CHECK(!pending.Has(42, Kind::Invite, 8));
    CHECK(pending.Reserve(42, Kind::Invite, 8));
    CHECK(pending.Reserve(43, Kind::Invite, 7));

    pending.Release(42, Kind::Invite, 7);
    CHECK(pending.Reserve(42, Kind::Invite, 7));
}

TEST(group_call_not_in_world_is_reachable_and_waits_for_the_bot)
{
    // found by the in-or-out-of-world lookup, but between maps
    Facts facts;
    facts.found = true;
    facts.inWorld = false;
    facts.hasInvite = true;
    CHECK(Decide(RulesFor(Kind::Accept), 0, facts) == Drop::NotInWorld);
    CHECK(Decide(RulesFor(Kind::Leave), 0, facts) == Drop::NotInWorld);
    CHECK(Decide(RulesFor(Kind::Party), 0, facts) == Drop::NotInWorld);
    CHECK(Decide(RulesFor(Kind::Invite), 0, facts) == Drop::NotInWorld);

    // an invite answer and a leave wait for it, a bounded number of runs; a party and an invite are asked again later
    CHECK(ShouldRetry(Drop::NotInWorld, Kind::Accept, 0));
    CHECK(ShouldRetry(Drop::NotInWorld, Kind::Leave, MAX_OUT_OF_WORLD_RETRIES - 1));
    CHECK(ShouldRetry(Drop::NotInWorld, Kind::LeaveAfterMatch, 5));
    CHECK(!ShouldRetry(Drop::NotInWorld, Kind::Accept, MAX_OUT_OF_WORLD_RETRIES));
    CHECK(!ShouldRetry(Drop::NotInWorld, Kind::Party, 0));
    CHECK(!ShouldRetry(Drop::NotInWorld, Kind::Invite, 0));
    CHECK(!ShouldRetry(Drop::Gone, Kind::Accept, 0));
    CHECK(!ShouldRetry(Drop::NoInvite, Kind::Accept, 0));
}

TEST(group_call_finder_leave_goes_by_guid_and_needs_no_map)
{
    // the battleground accept far-teleports the bot in the same tick
    Facts facts;
    facts.found = true;
    facts.inWorld = false;
    CHECK(Decide(RulesFor(Kind::Finder), 0, facts) == Drop::None);
}
