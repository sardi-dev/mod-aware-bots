#include "TestHarness.h"
#include "PathGatePolicy.h"

using namespace PathGatePolicy;

TEST(path_gate_type_bits_close_the_gate_they_name)
{
    // The core sets NOPATH and SHORT on their own (PathGenerator.cpp:323, 379, 431, 438, 458).
    CHECK(GateOfType(0) == Gate::NOT_BUILT);
    CHECK(GateOfType(TYPE_NOPATH) == Gate::NO_PATH);
    CHECK(GateOfType(TYPE_NORMAL | TYPE_NOPATH) == Gate::NO_PATH);
    CHECK(GateOfType(TYPE_SHORT) == Gate::TOO_LONG);
    CHECK(GateOfType(TYPE_INCOMPLETE | TYPE_SHORT) == Gate::TOO_LONG);
    CHECK(GateOfType(TYPE_SHORTCUT) == Gate::NOT_A_WALK);
}
TEST(path_gate_a_normal_or_incomplete_path_is_left_to_the_later_checks)
{
    CHECK(GateOfType(TYPE_NORMAL) == Gate::OPEN);
    CHECK(GateOfType(TYPE_INCOMPLETE) == Gate::OPEN);
    CHECK(GateOfType(TYPE_NORMAL | TYPE_NOT_USING_PATH) == Gate::OPEN);
}
TEST(path_gate_a_missing_ground_height_names_itself_before_the_path)
{
    CHECK(RefusalGate(false, Gate::OPEN) == Gate::NO_GROUND);
    CHECK(RefusalGate(false, Gate::NOT_BUILT) == Gate::NO_GROUND);
    CHECK(RefusalGate(true, Gate::SEGMENT_IN_AIR) == Gate::SEGMENT_IN_AIR);
    CHECK(RefusalGate(true, Gate::OPEN) == Gate::OPEN);
}
TEST(path_gate_every_gate_has_its_own_text)
{
    Gate const all[] = {Gate::OPEN, Gate::NO_GROUND, Gate::NOT_BUILT, Gate::NO_PATH, Gate::TOO_LONG,
                        Gate::NOT_A_WALK, Gate::SHORTCUT_IN_WATER, Gate::SHORTCUT_MAP, Gate::SEGMENT_IN_AIR,
                        Gate::SEGMENT_UNDER_FLOOR, Gate::SEGMENT_IN_TERRAIN};
    for (size_t i = 0; i < sizeof(all) / sizeof(all[0]); ++i)
    {
        CHECK(GateText(all[i])[0] != '?');
        for (size_t j = i + 1; j < sizeof(all) / sizeof(all[0]); ++j)
            CHECK(std::string(GateText(all[i])) != GateText(all[j]));
    }
}
