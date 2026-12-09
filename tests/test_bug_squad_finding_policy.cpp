/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#include "TestHarness.h"
#include "BugSquadFindingPolicy.h"

using namespace BugSquadFindingPolicy;

TEST(BugSquadGiverAndEnderGates)
{
    GiverCheck g; g.entity = {"npc", 42};
    CHECK(!CheckGiver(g).failed);
    g.inRange = true;
    CHECK(CheckGiver(g).reason == "no giver found");
    g.loaded = true; CHECK(CheckGiver(g).reason == "giver dead");
    g.alive = true; CHECK(CheckGiver(g).reason == "giver in another phase");
    g.samePhase = true; CHECK(CheckGiver(g).reason == "giver has no questgiver flag");
    g.questGiver = true; CHECK(!CheckGiver(g).failed);
    g.entity = {"object", 7}; g.loaded = false;
    CHECK(CheckGiver(g).entity.type == "object");

    EnderCheck e; e.entity = {"npc", 9}; e.atEnder = true;
    CHECK(!CheckEnder(e).failed);
    e.complete = true; CHECK(CheckEnder(e).reason == "no ender found by the search around the bot");
    e.loaded = true; CHECK(CheckEnder(e).reason == "ender dead");
    e.alive = true; CHECK(CheckEnder(e).reason == "ender in another phase");
    e.samePhase = true; CHECK(CheckEnder(e).reason == "ender hostile");
    e.friendly = true; CHECK(CheckEnder(e).reason == "ender has no questgiver flag now");
    e.questGiver = true; CHECK(CheckEnder(e).reason == "reward refused");
    e.canReward = true; CHECK(CheckEnder(e).reason == "core interaction check fails");
    e.interact = true; CHECK(!CheckEnder(e).failed);
    e.atEnder = false; e.loaded = false; CHECK(!CheckEnder(e).failed);
}

TEST(BugSquadObjectiveDropAndService)
{
    ObjectiveCheck o; o.entity = {"quest", 5}; o.threshold = 3; o.actions = 2;
    CHECK(!CheckObjective(o).failed);
    o.actions = 3; CHECK(CheckObjective(o).kind == "objective_uncreditable");
    o.progressAfter = 1; CHECK(!CheckObjective(o).failed);
    o.threshold = 0; o.progressAfter = 0; CHECK(!CheckObjective(o).failed);
    DropCheck d; d.entity = {"npc", 8}; d.threshold = 3; d.kills = 3;
    CHECK(!CheckDrop(d).failed);
    d.questCondition = true; CHECK(CheckDrop(d).kind == "quest_item_no_drop");
    d.drops = 1; CHECK(!CheckDrop(d).failed);
    d.drops = 0; d.kills = 2; CHECK(!CheckDrop(d).failed);
    ServiceCheck s; s.entity = {"npc", 1}; s.emptyOrDeadEnd = true;
    CHECK(!CheckService(s).failed);
    s.opened = true; CHECK(CheckService(s).kind == "vendor_empty");
    s.service = Service::Trainer; CHECK(CheckService(s).kind == "trainer_empty");
    s.service = Service::Flightmaster; CHECK(CheckService(s).kind == "flightmaster_no_nodes");
    s.service = Service::Gossip; CHECK(CheckService(s).kind == "gossip_dead_end");
    s.emptyOrDeadEnd = false; CHECK(!CheckService(s).failed);
}

TEST(BugSquadRetriesAndDedupe)
{
    std::vector<Attempt> a;
    CHECK(NextRetry(a).next == Method::Path);
    a.push_back({Method::Path, false, "old"});
    a.push_back({Method::Path, false, "new"});
    CHECK(NextRetry(a).next == Method::AlternatePath);
    CHECK(NextRetry(a).evidence == "path:new");
    ReachabilityCheck r; r.entity = {"spot", 10}; r.threshold = 2; r.attempts = a;
    CHECK(!CheckReachability(r).failed);
    a.push_back({Method::AlternatePath, false, "E2"});
    r.attempts = a; CHECK(CheckReachability(r).failed);
    CHECK(NextRetry(a).next == Method::MountOff);
    a.push_back({Method::MountOff, false, "E3"});
    CHECK(NextRetry(a).next == Method::UnseenHop);
    a.push_back({Method::UnseenHop, false, "E4"});
    CHECK(NextRetry(a).giveUp);
    a.back().succeeded = true; r.attempts = a;
    CHECK(NextRetry(a).complete); CHECK(!NextRetry(a).giveUp); CHECK(!CheckReachability(r).failed);
    Finding f = Fail("unreachable_spot", r.entity, "no path to target", "");
    std::vector<ReportStamp> stamps = {{"BugOne", f.kind, f.entity, 100}};
    CHECK(!ReportDue(stamps, "BugOne", f, 199, 100));
    CHECK(ReportDue(stamps, "BugOne", f, 200, 100));
    CHECK(ReportDue(stamps, "BugTwo", f, 101, 100));
    CHECK(!ReportDue(stamps, "BugOne", f, 99, 100));
    f.entity.id++; CHECK(ReportDue(stamps, "BugOne", f, 101, 100));
    CHECK(!ReportDue(stamps, "BugOne", Finding{}, 200, 100));
}

TEST(BugSquadLogFormat)
{
    Finding f = Fail("vendor_empty", {"npc", 42}, "vendor list empty", "quote \" and\ncontrol\tend");
    LogContext c; c.map = 1; c.x = 1.25; c.y = -2; c.z = 3;
    c.bot = "Bug One";
    CHECK(FormatLine(c, f) == "[BUGSQUAD] kind=vendor_empty entity=npc:42 map=1 pos=(1.2,-2.0,3.0) bot=Bug_One evidence=\"quote ' andcontrolend\" reason=\"vendor list empty\"");
    f.evidence = std::string(TEXT_LIMIT + 20, 'x'); f.reason = std::string(TEXT_LIMIT + 20, 'y');
    std::string line = FormatLine(c, f);
    CHECK(line.find(std::string(TEXT_LIMIT + 1, 'x')) == std::string::npos);
    CHECK(line.find(std::string(TEXT_LIMIT + 1, 'y')) == std::string::npos);
}

TEST(BugSquadGiverReasonsAreStable)
{
    GiverCheck c; c.entity = {"npc", 42}; c.evidence = "nearby"; c.inRange = true;
    std::vector<Finding> findings;
    findings.push_back(CheckGiver(c)); c.loaded = true;
    findings.push_back(CheckGiver(c)); c.alive = true;
    findings.push_back(CheckGiver(c)); c.samePhase = true;
    findings.push_back(CheckGiver(c)); c.questGiver = true;
    CHECK(!CheckGiver(c).failed);
    for (Finding const& f : findings)
    {
        CHECK(f.failed); CHECK(f.kind == "quest_giver_missing");
        CHECK(f.entity.id == 42); CHECK(f.evidence == "nearby");
        CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
    }
}

TEST(BugSquadEnderReasonsAreStable)
{
    EnderCheck c; c.entity = {"npc", 9}; c.complete = true; c.atEnder = true;
    std::vector<Finding> findings;
    findings.push_back(CheckEnder(c)); c.loaded = true;
    findings.push_back(CheckEnder(c)); c.alive = true;
    findings.push_back(CheckEnder(c)); c.samePhase = true;
    findings.push_back(CheckEnder(c)); c.friendly = true;
    findings.push_back(CheckEnder(c)); c.questGiver = true;
    findings.push_back(CheckEnder(c)); c.canReward = true;
    findings.push_back(CheckEnder(c)); c.interact = true;
    CHECK(!CheckEnder(c).failed);
    for (Finding const& f : findings)
    {
        CHECK(f.failed); CHECK(f.kind == "quest_ender_unusable");
        CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
    }
}

TEST(BugSquadObjectiveThresholdAndReason)
{
    ObjectiveCheck c; c.entity = {"quest", 5}; c.threshold = 3; c.actions = 2; c.evidence = "target=wolf";
    CHECK(!CheckObjective(c).failed);
    c.actions = 3; Finding f = CheckObjective(c);
    CHECK(f.failed); CHECK(f.reason == "no objective progress");
    CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
    CHECK(f.evidence == "actions=3 target=wolf");
    c.progressAfter = 1; CHECK(!CheckObjective(c).failed);
    c.threshold = 0; CHECK(!CheckObjective(c).failed);
}

TEST(BugSquadDropThresholdAndReason)
{
    DropCheck c; c.entity = {"npc", 8}; c.questCondition = true; c.threshold = 3; c.kills = 2;
    CHECK(!CheckDrop(c).failed);
    c.kills = 3; Finding f = CheckDrop(c);
    CHECK(f.failed); CHECK(f.reason == "no quest item drop");
    CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
    c.drops = 1; CHECK(!CheckDrop(c).failed);
    c.drops = 0; c.threshold = 0; CHECK(!CheckDrop(c).failed);
}

TEST(BugSquadEachServiceOpenAndEmpty)
{
    struct Expected { Service service; char const* kind; char const* reason; };
    Expected const cases[] = {{Service::Vendor, "vendor_empty", "vendor list empty"},
        {Service::Trainer, "trainer_empty", "trainer list empty"},
        {Service::Flightmaster, "flightmaster_no_nodes", "flightmaster has no nodes"},
        {Service::Gossip, "gossip_dead_end", "gossip option leads nowhere"}};
    for (Expected const& expected : cases)
    {
        ServiceCheck c; c.service = expected.service; c.opened = true;
        CHECK(!CheckService(c).failed);
        c.emptyOrDeadEnd = true; Finding f = CheckService(c);
        CHECK(f.failed); CHECK(f.kind == expected.kind); CHECK(f.reason == expected.reason);
        CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
        c.opened = false; CHECK(!CheckService(c).failed);
    }
    ServiceCheck invalid; invalid.service = static_cast<Service>(99);
    invalid.opened = true; invalid.emptyOrDeadEnd = true; CHECK(!CheckService(invalid).failed);
}

TEST(BugSquadRetrySequenceLastErrorsAndSuccess)
{
    std::vector<Attempt> attempts;
    CHECK(NextRetry(attempts).next == Method::Path);
    attempts.push_back({Method::Path, false, "old"});
    CHECK(NextRetry(attempts).next == Method::AlternatePath);
    attempts.push_back({Method::Path, false, "latest"});
    attempts.push_back({Method::AlternatePath, false, "blocked"});
    CHECK(NextRetry(attempts).next == Method::MountOff);
    attempts.push_back({Method::MountOff, false, std::string(35, 'x')});
    CHECK(NextRetry(attempts).next == Method::UnseenHop);
    attempts.push_back({Method::UnseenHop, false, "no landing"});
    RetryDecision d = NextRetry(attempts);
    CHECK(d.giveUp); CHECK(!d.complete);
    CHECK(d.evidence == "path:latest; alternate_path:blocked; mount_off:" + std::string(30, 'x') + "; unseen_hop:no landing");
    attempts.back().succeeded = true; d = NextRetry(attempts);
    CHECK(d.complete); CHECK(!d.giveUp);
    CHECK(std::string(MethodName(static_cast<Method>(99))) == "unknown");
}

TEST(BugSquadReachabilityCountsDistinctMethods)
{
    ReachabilityCheck c; c.entity = {"spot", 10}; c.threshold = 2; c.evidence = "target=hill";
    c.attempts = {{Method::Path, false, "blocked"}, {Method::Path, false, "again"}};
    CHECK(!CheckReachability(c).failed);
    c.attempts.push_back({Method::AlternatePath, false, "steep"});
    Finding f = CheckReachability(c);
    CHECK(f.failed); CHECK(f.reason == "no path to target");
    CHECK(f.reason.find_first_of("0123456789") == std::string::npos);
    CHECK(f.evidence == "path:again; alternate_path:steep target=hill");
    c.attempts.push_back({Method::MountOff, false, "blocked"});
    c.attempts.push_back({Method::UnseenHop, false, "blocked"});
    c.threshold = 4; CHECK(CheckReachability(c).failed);
    c.threshold = 0; CHECK(!CheckReachability(c).failed);
    c.threshold = 2; c.attempts.push_back({Method::MountOff, true, ""});
    CHECK(!CheckReachability(c).failed);
}

TEST(BugSquadReportDueUsesFullKeyAndCooldown)
{
    Finding f = Fail("vendor_empty", {"npc", 42}, "vendor list empty", "");
    std::vector<ReportStamp> stamps = {{"one", f.kind, f.entity, 100}};
    CHECK(!ReportDue(stamps, "one", f, 199, 100));
    CHECK(ReportDue(stamps, "one", f, 200, 100));
    CHECK(!ReportDue(stamps, "one", f, 99, 100));
    CHECK(ReportDue(stamps, "two", f, 101, 100));
    f.kind = "trainer_empty"; CHECK(ReportDue(stamps, "one", f, 101, 100));
    f.kind = "vendor_empty"; f.entity.type = "object"; CHECK(ReportDue(stamps, "one", f, 101, 100));
    f.entity.type = "npc"; f.entity.id = 43; CHECK(ReportDue(stamps, "one", f, 101, 100));
    CHECK(!ReportDue(stamps, "one", Finding{}, 200, 100));
}

TEST(BugSquadCleanControlsTokensAndUtf8Limit)
{
    CHECK(Clean("a\"b\nc\td\x7f", 50) == "a'bcd");
    CHECK(Clean("a b=\"c", 50, true) == "a_b__c");
    CHECK(Clean("\n\t", 50, true) == "unknown");
    CHECK(Clean("abcdef", 3) == "abc");
    CHECK(Clean("ab\xc3\xa9z", 3) == "ab");
    CHECK(Clean("ab\xc3\xa9z", 4) == "ab\xc3\xa9");
    CHECK(Clean("a\xf0\x9f\x98\x80z", 4) == "a");
    CHECK(Clean("a\xf0\x9f\x98\x80z", 5) == "a\xf0\x9f\x98\x80");
}

TEST(BugSquadFormatLineSecondGolden)
{
    LogContext c; c.map = 530; c.x = -12.5; c.y = 0; c.z = -99.25; c.bot = "Scout";
    Finding f = Fail("unreachable_spot", {"spot", 7}, "no path to target", "path:blocked");
    CHECK(FormatLine(c, f) == "[BUGSQUAD] kind=unreachable_spot entity=spot:7 map=530 pos=(-12.5,0.0,-99.2) bot=Scout evidence=\"path:blocked\" reason=\"no path to target\"");
}

TEST(BugSquadRecordReportBoundsAndDeduplicates)
{
    std::vector<ReportStamp> stamps;
    Finding f = Fail("vendor_empty", {"npc", 1}, "empty", "");
    CHECK(!RecordReport(stamps, "BugOne", f, 10, 100, 0));
    CHECK(RecordReport(stamps, "BugOne", f, 10, 100, 2));
    CHECK(!RecordReport(stamps, "BugOne", f, 11, 100, 2));
    f.entity.id = 2; CHECK(RecordReport(stamps, "BugOne", f, 12, 100, 2));
    f.entity.id = 3; CHECK(RecordReport(stamps, "BugOne", f, 13, 100, 2));
    CHECK(stamps.size() == 2); CHECK(stamps.front().entity.id == 2);
    f.entity.id = 1; CHECK(RecordReport(stamps, "BugOne", f, 14, 100, 2));
    CHECK(stamps.size() == 2);
}

TEST(BugSquadReserveRetryLadder)
{
    using namespace BugSquadFindingPolicy;
    std::vector<Attempt> attempts;
    CHECK(ReserveRetry(attempts, "stuck").next == Method::AlternatePath);
    CHECK(attempts.size() == 2);
    CHECK(ReserveRetry(attempts, "still stuck").next == Method::MountOff);
    CHECK(ReserveRetry(attempts, "still stuck").next == Method::UnseenHop);
    CHECK(ReserveRetry(attempts, "still stuck").giveUp);
    CHECK(attempts.size() == 4);
}
