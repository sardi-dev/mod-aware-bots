/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */
#include "DropLinkPolicy.h"
#include "TestHarness.h"

TEST(drop_link_qualifies_only_for_group_below)
{
    using namespace DropLinkPolicy;
    Point const bot = {523.2f, 581.3f, 666.8f};
    Point const leader = {540.0f, 600.0f, 298.1f};
    Link const* link = Find(601, bot, leader);
    CHECK(link != nullptr);
    CHECK(link && AtEdge(*link, bot));
    CHECK(Find(600, bot, leader) == nullptr);
    CHECK(Find(601, {523.2f, 581.3f, 666.7f}, leader) == nullptr);
    CHECK(Find(601, bot, {540.0f, 600.0f, 566.9f}) == nullptr);
    CHECK(Find(601, bot, {740.1f, 600.0f, 298.1f}) == nullptr);
    CHECK(Find(601, leader, bot) == nullptr);
    CHECK(Find(601, bot, {740.0f, 600.0f, 566.8f}) != nullptr);
}

TEST(drop_link_walks_to_edge_and_requires_incomplete_path)
{
    using namespace DropLinkPolicy;
    Point const leader = {480.0f, 600.0f, 298.3f};
    Point const bot = {500.0f, 581.3f, 667.0f};
    Link const* link = Find(601, bot, leader);
    CHECK(link != nullptr);
    CHECK(link && !AtEdge(*link, bot));
    CHECK(link && AtEdge(*link, {link->edge.x + 8.0f, link->edge.y, link->edge.z}));
    CHECK(MayFollow(false, false, false));
    CHECK(!MayFollow(true, false, false));
    CHECK(!MayFollow(false, true, false));
    CHECK(!MayFollow(false, false, true));
    CHECK(!UseLink(false, false));
    CHECK(UseLink(true, false));
    CHECK(UseLink(false, true));
}
