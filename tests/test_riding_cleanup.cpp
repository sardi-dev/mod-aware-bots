#include "RidingPolicy.h"
#include "TestHarness.h"

TEST(riding_cleanup_spell_and_mount_level_edges)
{
    using namespace RidingPolicy;
    RidingGates const gates = {20, 40, 60, 70};
    struct Case { std::uint32_t spell, level; };
    Case const cases[] = {{33388, 20}, {33391, 40}, {34090, 60}, {90267, 60},
        {54197, 60}, {34091, 70}, {90265, 80}, {115913, 90},
        {470, 20}, {23228, 40}, {32235, 60}, {32242, 70},
        {6654, 20}, {23250, 40}, {32244, 60}, {32295, 70}};
    for (auto const& entry : cases)
    {
        CHECK(RidingSpellAboveLevel(entry.spell, entry.level - 1, gates));
        CHECK(!RidingSpellAboveLevel(entry.spell, entry.level, gates));
    }
    CHECK(!RidingSpellAboveLevel(1234567, 1, gates));
}

TEST(riding_cleanup_skill_caps)
{
    using namespace RidingPolicy;
    RidingGates const gates = {20, 40, 60, 70};
    CHECK(MaximumRidingSkill(19, gates) == 0);
    CHECK(MaximumRidingSkill(20, gates) == 75);
    CHECK(MaximumRidingSkill(39, gates) == 75);
    CHECK(MaximumRidingSkill(40, gates) == 150);
    CHECK(MaximumRidingSkill(59, gates) == 150);
    CHECK(MaximumRidingSkill(60, gates) == 225);
    CHECK(MaximumRidingSkill(69, gates) == 225);
    CHECK(MaximumRidingSkill(70, gates) == 300);
    CHECK(MaximumRidingSkill(79, gates) == 300);
    CHECK(MaximumRidingSkill(80, gates) == 375);
    CHECK(MaximumRidingSkill(90, gates) == 375);
}
