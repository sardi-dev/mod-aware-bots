#include "RetiredTalentPolicy.h"
#include "TestHarness.h"

TEST(retired_talent_requires_a_different_existing_pick)
{
    std::set<uint32_t> const retired = {114556};
    CHECK(RetiredTalentPolicy::ShouldSwap(114556, 49039, retired));
    CHECK(!RetiredTalentPolicy::ShouldSwap(49039, 114556, retired));
    CHECK(!RetiredTalentPolicy::ShouldSwap(114556, 114556, retired));
    CHECK(!RetiredTalentPolicy::ShouldSwap(114556, 0, retired));
    CHECK(!RetiredTalentPolicy::ShouldSwap(0, 49039, retired));
    CHECK(!RetiredTalentPolicy::ShouldSwap(114556, 49039, {}));
}
