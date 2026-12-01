#include "GatherSummaryPolicy.h"
#include "TestHarness.h"

using namespace GatherSummaryPolicy;

TEST(gather_summary_skill_gain_counts_only_a_rise_since_the_last_sighting)
{
    CHECK(SkillGain(false, 0, 40) == 0);
    CHECK(SkillGain(true, 40, 43) == 3);
    CHECK(SkillGain(true, 40, 40) == 0);
    CHECK(SkillGain(true, 40, 1) == 0);
}

TEST(gather_summary_the_window_ends_on_time_or_a_clock_that_went_back)
{
    CHECK(!WindowDue(3600, 1000, 1000 + 3599));
    CHECK(WindowDue(3600, 1000, 1000 + 3600));
    CHECK(WindowDue(3600, 1000, 999));
    CHECK(!WindowDue(0, 1000, 999999));
}

TEST(gather_summary_the_four_gathering_skills_are_named)
{
    CHECK(SkillOf(Kind::Herbalism) == 182 && SkillOf(Kind::Mining) == 186);
    CHECK(SkillOf(Kind::Fishing) == 356 && SkillOf(Kind::Skinning) == 393);
    CHECK(std::string(Name(Kind::Skinning)) == "skinning");
}

TEST(gather_summary_the_line_counts_nodes_bots_and_points_by_skill)
{
    Window w;
    w.Record(Kind::Herbalism, 10, 1);
    w.Record(Kind::Herbalism, 10, 0);
    w.Record(Kind::Herbalism, 11, 2);
    w.Record(Kind::Mining, 10, 1);
    w.Record(Kind::Skinning, 12, 0);
    CHECK(w.TotalNodes() == 5);
    std::string const line = Line(w, 3600);
    CHECK(line.find("[GATHER] summary: window=3600s nodes=5 bots=3 points=4") == 0);
    CHECK(line.find("herbalism=3/2/3") != std::string::npos);
    CHECK(line.find("mining=1/1/1") != std::string::npos);
    CHECK(line.find("fishing=0/0/0") != std::string::npos);
    CHECK(line.find("skinning=1/1/0") != std::string::npos);
}

TEST(gather_summary_an_empty_window_writes_zeros)
{
    Window w;
    CHECK(w.TotalNodes() == 0);
    CHECK(Line(w, 60).find("nodes=0 bots=0 points=0") != std::string::npos);
}
