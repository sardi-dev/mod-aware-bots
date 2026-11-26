#include "TestHarness.h"
#include "CrowdControlMarkPolicy.h"

TEST(cc_mark_types)
{
    using namespace CrowdControlMarkPolicy;
    using CrowdControlDutyPolicy::Spell;
    CHECK(TypeFits(Spell::Sap, Type::Demon, false));
    CHECK(!TypeFits(Spell::Sap, Type::Demon, true));
    CHECK(!TypeFits(Spell::Sap, Type::Undead, false));
    CHECK(TypeFits(Spell::ShackleUndead, Type::Undead, false));
    CHECK(!TypeFits(Spell::ShackleUndead, Type::Humanoid, false));
    CHECK(TypeFits(Spell::Hibernate, Type::Dragonkin, false));
    CHECK(!TypeFits(Spell::Hibernate, Type::Humanoid, false));
    CHECK(TypeFits(Spell::Polymorph, Type::Beast, false));
    CHECK(!TypeFits(Spell::Polymorph, Type::Demon, false));
    CHECK(TypeFits(Spell::Hex, Type::Humanoid, false));
    CHECK(!TypeFits(Spell::Hex, Type::Undead, false));
    CHECK(TypeFits(Spell::Repentance, Type::Giant, false));
    CHECK(!TypeFits(Spell::Repentance, Type::Beast, false));
    CHECK(TypeFits(Spell::FreezingTrap, Type::Other, false));
    CHECK(!TypeFits(Spell::Cyclone, Type::Beast, false));
}

TEST(cc_mark_pack_gate_and_farthest)
{
    using namespace CrowdControlMarkPolicy;
    CHECK(!PackEligible(3));
    CHECK(PackEligible(4));
    CHECK(CanAdd(0));
    CHECK(CanAdd(1));
    CHECK(!CanAdd(2));
    Pick pick;
    pick.Add(5, 8, true);
    pick.Add(4, 10, false);
    pick.Add(9, 10, true);
    pick.Add(7, 10, true);
    CHECK(pick.guid == 7);
}
