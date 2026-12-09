/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "TestHarness.h"

#include "StartEnclosurePolicy.h"

using namespace StartEnclosurePolicy;

TEST(start_enclosure_gnome_start_leaves_by_teleport_to_surface)
{
    CHECK(ExitSpellForStart(0, 5495) == 86278u);
    CHECK(ExitSpellForStart(0, 1) == 0u);
    CHECK(ExitSpellForStart(1, 5495) == 0u);
}

TEST(start_enclosure_stuck_spots_inside_the_pocket_match)
{
    // [UNSTUCK] positions of 2026-11-25 to 2026-12-07
    CHECK(ExitSpellAt(0, -4983.4f, 877.7f, 274.4f) == 86278u);
    CHECK(ExitSpellAt(0, -5165.1f, 657.9f, 288.0f) == 86278u);
    CHECK(ExitSpellAt(0, -4920.1f, 774.8f, 276.2f) == 86278u);
}

TEST(start_enclosure_surface_and_other_maps_do_not_match)
{
    CHECK(ExitSpellAt(0, -5041.6f, 799.6f, 572.9f) == 0u);   // the Dun Morogh mesh above
    CHECK(ExitSpellAt(0, -5201.4f, 477.9f, 388.5f) == 0u);   // the exit target itself
    CHECK(ExitSpellAt(1, -4983.4f, 877.7f, 274.4f) == 0u);
    CHECK(ExitSpellAt(0, -5528.9f, -660.7f, 393.4f) == 0u);
}

// BT-960: the gnome start bind that sent 41 characters back into the pocket.
TEST(start_enclosure_hearth_bound_inside_leads_back_in)
{
    CHECK(StartEnclosurePolicy::HearthLeadsInside(0, -4983.0f, 878.0f, 274.0f));
    // Kharanos inn on the open Dun Morogh mesh, and the same x, y on the surface above the pocket.
    CHECK(!StartEnclosurePolicy::HearthLeadsInside(0, -5601.0f, -531.0f, 399.0f));
    CHECK(!StartEnclosurePolicy::HearthLeadsInside(0, -4983.0f, 878.0f, 560.0f));
    CHECK(!StartEnclosurePolicy::HearthLeadsInside(1, -4983.0f, 878.0f, 274.0f));
}
