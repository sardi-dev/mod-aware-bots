#include "TestHarness.h"
#include "DoorBarrierPolicy.h"

using DoorBarrierPolicy::IsEffectDoodad;

TEST(door_barrier_forge_fires_are_effects)
{
    // Utgarde Keep, map 574: the three forge fires; their model is Vr_Forgefire_01.m2.
    CHECK(IsEffectDoodad("Doodad_VR_ForgeFire_First", "Vr_Forgefire_01.m2"));
    CHECK(IsEffectDoodad("Doodad_VR_ForgeFire_Second", "Vr_Forgefire_01.m2"));
    CHECK(IsEffectDoodad("Doodad_VR_ForgeFire_Third", ""));
    CHECK(IsEffectDoodad("", "Vr_Forgefire_01.m2"));
}

TEST(door_barrier_other_effect_doodads)
{
    CHECK(IsEffectDoodad("Doodad_Kael_Explode_FX_Left01", "Kael_Explode_Fx_Left.m2"));
    CHECK(IsEffectDoodad("Doodad_Azjol_Platform_FX_01", ""));
    CHECK(IsEffectDoodad("Doodad_Coilfang_steam_off_on01", ""));
    CHECK(IsEffectDoodad("Zul'Aman - Altar Torch - Bear God", ""));
    CHECK(IsEffectDoodad("Brazier", "Be_Campfire02.m2"));
    CHECK(IsEffectDoodad("Doodad_Uldum_LaserBeams_01", ""));
}

TEST(door_barrier_real_barriers_keep_blocking)
{
    CHECK(!IsEffectDoodad("Iron Clad Door", ""));
    CHECK(!IsEffectDoodad("Doodad_Portcullis_Gronn01", ""));
    // Fire barriers of raids and dungeons carry a barrier word and stay doors.
    CHECK(!IsEffectDoodad("Fire Wall", "Firewall.m2"));
    CHECK(!IsEffectDoodad("Large Firewall Door", ""));
    CHECK(!IsEffectDoodad("Flame Walls", ""));
    CHECK(!IsEffectDoodad("Fire Field", ""));
    CHECK(!IsEffectDoodad("Ruby Sanctum Halion Flame Ring", ""));
    CHECK(!IsEffectDoodad("Doodad_Hellfire_DW_PrisonEntry01", "Hellfire_Dw_Mainprisonentry.m2"));
    CHECK(!IsEffectDoodad("Doodad_ND_WinterOrc_Wall_GateFX_Door01", ""));
    // A barrier word in the model name alone is enough.
    CHECK(!IsEffectDoodad("Doodad_VR_ForgeFire_First", "Vr_Forgefire_Door.m2"));
}

TEST(door_barrier_plain_names_are_not_effects)
{
    CHECK(!IsEffectDoodad("", ""));
    CHECK(!IsEffectDoodad("unk name", ""));
    CHECK(!IsEffectDoodad("Cannon", "Defias_Cannon.m2"));
}

TEST(door_barrier_words_match_whole_name_parts_only)
{
    // "ember" inside "Chamber", "fx" inside a longer word: not an effect
    CHECK(!IsEffectDoodad("Doodad_ChamberSeal01", "ChamberSeal01.m2"));
    CHECK(!IsEffectDoodad("Membership_Hatch", "Hatch.m2"));
    // camel case and underscores still split the parts
    CHECK(IsEffectDoodad("SteamVent_Doodad", "steamvent01.m2"));
    CHECK(IsEffectDoodad("Coilfang_Steam_On", "x.m2"));
}
