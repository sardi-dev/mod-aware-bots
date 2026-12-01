#include "TestHarness.h"
#include "ToESPolicy.h"

using namespace ToESPolicy;

// --- Gate -----------------------------------------------------------------------------------------------------------

TEST(toes_strategy_runs_on_the_two_normal_difficulties_only)
{
    CHECK(NormalDifficulty(3));   // 10 players normal
    CHECK(NormalDifficulty(4));   // 25 players normal
    CHECK(!NormalDifficulty(5));  // 10 players heroic
    CHECK(!NormalDifficulty(6));  // 25 players heroic
    CHECK(!NormalDifficulty(7));  // raid finder
    CHECK(!NormalDifficulty(0));
    CHECK(MAP_ID == 996);
}

TEST(toes_damage_dealers_keep_the_focus_target_against_the_stock_assist)
{
    CHECK(HoldFocus(true, true));
    CHECK(!HoldFocus(true, false));   // nothing to focus: the stock choice works
    CHECK(!HoldFocus(false, true));   // tanks and healers keep their own logic
}

// --- Protectors of the Endless ------------------------------------------------------------------------------------

TEST(toes_protector_kill_order_is_kaolan_regail_asani)
{
    CHECK(NextProtector(true, true, true) == NPC_KAOLAN);
    CHECK(NextProtector(false, true, true) == NPC_REGAIL);
    CHECK(NextProtector(false, false, true) == NPC_ASANI);
    CHECK(NextProtector(false, false, false) == 0);
    // Kaolan alive wins over a lower regail or asani whatever else stands
    CHECK(NextProtector(true, false, true) == NPC_KAOLAN);
    CHECK(NextProtector(true, true, false) == NPC_KAOLAN);
}

TEST(toes_damage_dealer_changes_target_only_off_the_kill_order_and_without_waters)
{
    CHECK(FocusProtector(true, NPC_KAOLAN, NPC_REGAIL, false));
    CHECK(FocusProtector(true, NPC_KAOLAN, 0, false));
    // Already on it
    CHECK(!FocusProtector(true, NPC_KAOLAN, NPC_KAOLAN, false));
    // No protector to choose
    CHECK(!FocusProtector(true, 0, NPC_KAOLAN, false));
    // The waters die first: the order waits
    CHECK(!FocusProtector(true, NPC_KAOLAN, NPC_REGAIL, true));
    // Tanks and healers are not told
    CHECK(!FocusProtector(false, NPC_KAOLAN, NPC_REGAIL, false));
}

TEST(toes_corrupted_waters_are_the_first_target)
{
    CHECK(FocusCorruptedWaters(true, true, false));
    CHECK(!FocusCorruptedWaters(true, true, true));
    CHECK(!FocusCorruptedWaters(true, false, false));
    CHECK(!FocusCorruptedWaters(false, true, false));
}

TEST(toes_damage_dealers_stay_inside_the_purified_radius_of_the_waters)
{
    // Spell.dbc: Purified reaches 15 yd; the guides say 20; the bots keep to the smaller with a yard of margin
    CHECK(WATERS_PURIFIED_RADIUS == 15.0f);
    CHECK(WATERS_STAND_LIMIT == 14.0f);
    CHECK(!StandByWaters(true, true, 14.0f));
    CHECK(StandByWaters(true, true, 14.01f));
    CHECK(StandByWaters(true, true, 30.0f));
    CHECK(!StandByWaters(true, false, 30.0f));
    CHECK(!StandByWaters(false, true, 30.0f));
    CHECK(WATERS_STAND_TARGET < WATERS_STAND_LIMIT);
}

TEST(toes_cleansing_waters_is_dispelled_by_one_bot_a_turn)
{
    CHECK(DispelCleansingWaters(true, true, true));
    CHECK(!DispelCleansingWaters(false, true, true));  // a class without an offensive dispel
    CHECK(!DispelCleansingWaters(true, false, true));  // nothing to remove
    CHECK(!DispelCleansingWaters(true, true, false));  // another bot just took the turn
}

TEST(toes_dispel_turn_lasts_one_global_cooldown)
{
    CHECK(DispelTurnReady(5000, 0));
    CHECK(!DispelTurnReady(5000, 4000));
    CHECK(!DispelTurnReady(5000, 3501));
    CHECK(DispelTurnReady(5000, 3500));
    CHECK(DispelTurnReady(5000, 100));
    // The millisecond counter wrapped: the old stamp is in the future of now, so the turn is ready
    CHECK(DispelTurnReady(10, 4000000000ull));
}

TEST(toes_lightning_prison_dispel_waits_for_the_heals)
{
    CHECK(DispelLightningPrison(true, true, false));
    CHECK(!DispelLightningPrison(true, true, true));
    CHECK(!DispelLightningPrison(true, false, false));
    CHECK(!DispelLightningPrison(false, true, false));
    // The stock party dispel on a stunned member waits too, but any other target is not touched
    CHECK(BlockPrisonDispel(true, true));
    CHECK(!BlockPrisonDispel(true, false));
    CHECK(!BlockPrisonDispel(false, true));
}

TEST(toes_defiled_ground_is_left_at_the_edge_plus_a_margin)
{
    CHECK(DEFILED_GROUND_RADIUS == 4.5f);
    CHECK(LeaveDefiledGround(0.0f));
    CHECK(LeaveDefiledGround(5.9f));
    CHECK(!LeaveDefiledGround(6.0f));
    CHECK(!LeaveDefiledGround(20.0f));
}

TEST(toes_no_area_attack_through_two_protectors_once_one_is_low)
{
    CHECK(BlockProtectorAoe(true, true, 2));
    CHECK(BlockProtectorAoe(true, true, 3));
    // One protector in reach: nothing to waste on another
    CHECK(!BlockProtectorAoe(true, true, 1));
    CHECK(!BlockProtectorAoe(true, true, 0));
    // Nobody below the line yet
    CHECK(!BlockProtectorAoe(true, false, 3));
    // Single-target spells pass
    CHECK(!BlockProtectorAoe(false, true, 3));
    CHECK(PROTECTOR_LOW_PCT == 20.0f);
}

// --- Tsulong --------------------------------------------------------------------------------------------------------

TEST(toes_tsulong_phase_reads_the_two_auras)
{
    CHECK(PhaseOf(true, false) == TsulongPhase::Night);
    CHECK(PhaseOf(false, true) == TsulongPhase::Day);
    CHECK(PhaseOf(false, false) == TsulongPhase::Unknown);
    // Never both in the script; the day aura wins if the core ever reports both mid-switch
    CHECK(PhaseOf(true, true) == TsulongPhase::Day);
}

TEST(toes_member_enters_the_sunbeam_with_high_stacks_and_room)
{
    CHECK(EnterSunbeam(true, false, false, DREAD_STACKS_ENTER, 0));
    CHECK(!EnterSunbeam(true, false, false, DREAD_STACKS_ENTER - 1, 0));
    // Room for three: two others may stand inside, a third would shrink it too far
    CHECK(EnterSunbeam(true, false, false, DREAD_STACKS_ENTER, 2));
    CHECK(!EnterSunbeam(true, false, false, DREAD_STACKS_ENTER, 3));
    // The tank that holds Tsulong stays where it is
    CHECK(!EnterSunbeam(true, true, false, DREAD_STACKS_ENTER + 10, 0));
    // Already inside, or not night
    CHECK(!EnterSunbeam(true, false, true, DREAD_STACKS_ENTER, 0));
    CHECK(!EnterSunbeam(false, false, false, DREAD_STACKS_ENTER, 0));
}

TEST(toes_member_leaves_the_sunbeam_when_the_stacks_are_gone)
{
    CHECK(LeaveSunbeam(true, false, true, 0));
    CHECK(!LeaveSunbeam(true, false, true, 1));
    CHECK(!LeaveSunbeam(true, false, false, 0));
    CHECK(!LeaveSunbeam(false, false, true, 0));
    // The tank with aggro does not walk off the boss
    CHECK(!LeaveSunbeam(true, true, true, 0));
}

TEST(toes_sunbeam_inside_follows_the_scale_of_the_beam)
{
    CHECK(InsideBeam(5.0f, 5.0f));
    CHECK(!InsideBeam(5.01f, 5.0f));
    CHECK(InsideBeam(0.0f, 1.0f));
    // A member walks to the middle third, well inside
    CHECK_NEAR(BeamStandDistance(6.0f), 2.0f, 0.001);
    CHECK(BeamStandDistance(5.0f) < 5.0f);
}

TEST(toes_unstable_sha_come_first)
{
    CHECK(FocusUnstableSha(true, true, false));
    CHECK(!FocusUnstableSha(true, true, true));
    CHECK(!FocusUnstableSha(true, false, false));
    CHECK(!FocusUnstableSha(false, true, false));
}

TEST(toes_terror_and_fright_spawns_wait_for_the_unstable_sha)
{
    CHECK(FocusTerror(true, true, false, true, false));
    CHECK(!FocusTerror(true, true, true, true, false));   // an Unstable Sha is up
    CHECK(!FocusTerror(true, false, false, true, false)); // night
    CHECK(!FocusTerror(true, true, false, false, false)); // nothing to hit
    CHECK(!FocusTerror(true, true, false, true, true));   // already on it
    CHECK(!FocusTerror(false, true, false, true, false)); // not a damage dealer
}

TEST(toes_tank_picks_the_terror_up_then_walks_it_to_the_front)
{
    // Not on the tank yet: pick it up
    CHECK(PickUpTerror(true, true, true, false));
    CHECK(!PickUpTerror(true, true, true, true));
    CHECK(!PickUpTerror(false, true, true, false));
    CHECK(!PickUpTerror(true, false, true, false));
    CHECK(!PickUpTerror(true, true, false, false));
    // On the tank: walk until the spot is within the tolerance
    CHECK(MoveTerror(true, true, true, TERROR_SPOT_TOLERANCE + 0.1f));
    CHECK(!MoveTerror(true, true, true, TERROR_SPOT_TOLERANCE));
    CHECK(!MoveTerror(true, true, false, 30.0f));
    CHECK(!MoveTerror(false, true, true, 30.0f));
    CHECK(!MoveTerror(true, false, true, 30.0f));
    CHECK(TERROR_DISTANCE == 20.0f);
}

TEST(toes_point_along_is_the_spot_in_front)
{
    Point const origin = {10.0f, 20.0f};
    Point const east = PointAlong(origin, 0.0f, 20.0f);
    CHECK_NEAR(east.x, 30.0, 0.001);
    CHECK_NEAR(east.y, 20.0, 0.001);
    Point const north = PointAlong(origin, 1.5707964f, 16.0f);
    CHECK_NEAR(north.x, 10.0, 0.001);
    CHECK_NEAR(north.y, 36.0, 0.001);
    CHECK_NEAR(Distance(origin, east), 20.0, 0.001);
}

TEST(toes_healers_stand_in_front_of_tsulong_by_day)
{
    CHECK(StandInFront(true, true, HEALER_FRONT_TOLERANCE + 0.1f));
    CHECK(!StandInFront(true, true, HEALER_FRONT_TOLERANCE));
    CHECK(!StandInFront(true, false, 50.0f));
    CHECK(!StandInFront(false, true, 50.0f));
}

TEST(toes_healers_heal_tsulong_when_nobody_is_critical)
{
    CHECK(HealTsulong(true, true, true, false));
    CHECK(!HealTsulong(true, true, true, true));    // a critical member comes first
    CHECK(!HealTsulong(true, true, false, false));  // he is whole
    CHECK(!HealTsulong(true, false, true, false));  // night: he is the enemy
    CHECK(!HealTsulong(false, true, true, false));
}

TEST(toes_nothing_harmful_aims_at_tsulong_by_day)
{
    CHECK(BlockDayHarm(true, true));
    CHECK(!BlockDayHarm(true, false));   // heals pass
    CHECK(!BlockDayHarm(false, true));   // other targets pass
}

// --- Lei Shi --------------------------------------------------------------------------------------------------------

TEST(toes_get_away_advances_to_the_stand_distance)
{
    CHECK(AdvanceOnLeiShi(true, true, GET_AWAY_MELEE_STAND + 0.1f));
    CHECK(!AdvanceOnLeiShi(true, true, GET_AWAY_MELEE_STAND));
    CHECK(AdvanceOnLeiShi(true, false, GET_AWAY_RANGED_STAND + 0.1f));
    CHECK(!AdvanceOnLeiShi(true, false, GET_AWAY_RANGED_STAND));
    // A caster closer than twenty yards stays: it never steps back
    CHECK(!AdvanceOnLeiShi(true, false, 8.0f));
    CHECK(!AdvanceOnLeiShi(false, true, 50.0f));
}

TEST(toes_hidden_lei_shi_is_seen_only_from_the_clue_range)
{
    CHECK(SeesHideClues(HIDE_CLUE_RANGE));
    CHECK(!SeesHideClues(HIDE_CLUE_RANGE + 0.1f));
    CHECK(SeesHideClues(0.0f));
}

TEST(toes_members_far_from_the_hidden_spot_spread_and_the_near_ones_attack_it)
{
    // Out of clue range and close to another member: spread
    CHECK(SpreadWhileHidden(true, false, HIDE_SPREAD_DISTANCE - 0.1f));
    CHECK(!SpreadWhileHidden(true, false, HIDE_SPREAD_DISTANCE));
    // In clue range: no spreading, area attack instead
    CHECK(!SpreadWhileHidden(true, true, 1.0f));
    CHECK(AreaAttackHiddenSpot(true, true));
    CHECK(!AreaAttackHiddenSpot(true, false));
    // She is not hidden: neither rule runs
    CHECK(!SpreadWhileHidden(false, false, 1.0f));
    CHECK(!AreaAttackHiddenSpot(false, true));
}

TEST(toes_hidden_lei_shi_takes_area_attacks_from_members_that_see_the_clues_only)
{
    CHECK(BlockHiddenHarm(true, true, false, true));   // a single-target attack
    CHECK(BlockHiddenHarm(true, true, false, false));
    CHECK(BlockHiddenHarm(true, true, true, false));   // an area attack from afar
    CHECK(!BlockHiddenHarm(true, true, true, true));   // an area attack from a member near the spot
    CHECK(!BlockHiddenHarm(true, false, false, false)); // heals and buffs pass
    CHECK(!BlockHiddenHarm(false, true, false, false)); // other targets pass
}

TEST(toes_protect_number_follows_her_health)
{
    CHECK(ProtectNumber(100.0f) == 0);
    CHECK(ProtectNumber(80.1f) == 0);
    CHECK(ProtectNumber(80.0f) == 1);
    CHECK(ProtectNumber(61.0f) == 1);
    CHECK(ProtectNumber(60.0f) == 2);
    CHECK(ProtectNumber(41.0f) == 2);
    CHECK(ProtectNumber(40.0f) == 3);
    CHECK(ProtectNumber(21.0f) == 3);
    CHECK(ProtectNumber(20.0f) == 4);
    CHECK(ProtectNumber(2.0f) == 4);
}

TEST(toes_two_tanks_swap_at_each_shield)
{
    // First and third shield: the second tank takes the protectors, the main tank holds Lei Shi
    CHECK(TankOnProtectors(false, 1));
    CHECK(!TankOnProtectors(true, 1));
    CHECK(TankOnLeiShi(true, 1));
    CHECK(!TankOnLeiShi(false, 1));
    // Second and fourth: the other way round
    CHECK(TankOnProtectors(true, 2));
    CHECK(!TankOnProtectors(false, 2));
    CHECK(TankOnLeiShi(false, 2));
    CHECK(!TankOnLeiShi(true, 2));
    CHECK(TankOnProtectors(false, 3));
    CHECK(TankOnProtectors(true, 4));
    // No shield number yet: no duty
    CHECK(!TankOnProtectors(true, 0));
    CHECK(!TankOnProtectors(false, 0));
    CHECK(!TankOnLeiShi(true, 0));
    CHECK(!TankOnLeiShi(false, 0));
    // Each shield gives each tank exactly one of the two jobs
    for (unsigned number = 1; number <= 4; ++number)
        CHECK(TankOnProtectors(true, number) != TankOnProtectors(false, number));
}

TEST(toes_shield_duties_need_the_shield_and_a_target)
{
    CHECK(FocusProtectorOfShield(true, true, true, false));
    CHECK(!FocusProtectorOfShield(true, false, true, false));
    CHECK(!FocusProtectorOfShield(true, true, false, false));
    CHECK(!FocusProtectorOfShield(true, true, true, true));
    CHECK(!FocusProtectorOfShield(false, true, true, false));

    CHECK(PickUpProtector(true, true, true, false));
    CHECK(!PickUpProtector(false, true, true, false));
    CHECK(!PickUpProtector(true, false, true, false));
    CHECK(!PickUpProtector(true, true, false, false));
    CHECK(!PickUpProtector(true, true, true, true));

    CHECK(TakeLeiShi(true, true, false));
    CHECK(!TakeLeiShi(true, true, true));
    CHECK(!TakeLeiShi(false, true, false));
    CHECK(!TakeLeiShi(true, false, false));
}

// --- Sha of Fear ----------------------------------------------------------------------------------------------------

TEST(toes_wall_stands_behind_the_light_as_seen_from_the_boss)
{
    Point const boss = {0.0f, 0.0f};
    Point const light = {0.0f, 30.0f};
    // Straight behind the light
    CHECK(BehindWall({0.0f, 40.0f}, light, boss));
    // Inside the 60 degree arc (about 29 degrees off the line)
    CHECK(BehindWall({5.5f, 40.0f}, light, boss));
    // Outside it (45 degrees)
    CHECK(!BehindWall({10.0f, 40.0f}, light, boss));
    // In front of the light, between it and the boss, or beside it
    CHECK(!BehindWall({0.0f, 20.0f}, light, boss));
    CHECK(!BehindWall({10.0f, 30.0f}, light, boss));
    // On the light itself there is no direction
    CHECK(!BehindWall(light, light, boss));
    // The boss on the light: no line to follow
    CHECK(!BehindWall({0.0f, 40.0f}, boss, boss));
}

TEST(toes_wall_spot_is_inside_the_wall)
{
    Point const boss = {-10.0f, 5.0f};
    Point const light = {20.0f, 5.0f};
    Point const spot = WallSpot(light, boss);
    CHECK_NEAR(spot.x, 20.0 + WALL_SPOT_DISTANCE, 0.001);
    CHECK_NEAR(spot.y, 5.0, 0.001);
    CHECK(BehindWall(spot, light, boss));
    // Whatever the direction
    Point const diagonalBoss = {0.0f, 0.0f};
    Point const diagonalLight = {20.0f, 20.0f};
    CHECK(BehindWall(WallSpot(diagonalLight, diagonalBoss), diagonalLight, diagonalBoss));
    // No line: the spot is the light
    CHECK_NEAR(WallSpot(boss, boss).x, boss.x, 0.001);
}

TEST(toes_breath_is_near_when_the_energy_bar_is_nearly_full)
{
    CHECK(!BreathNear(84.9f));
    CHECK(BreathNear(85.0f));
    CHECK(BreathNear(100.0f));
    CHECK(!BreathNear(0.0f));
}

TEST(toes_member_seeks_the_wall_only_while_it_matters)
{
    CHECK(SeekWall(true, false, false, true, false));
    CHECK(!SeekWall(false, false, false, true, false));  // no breath near
    CHECK(!SeekWall(true, true, false, true, false));    // the wall's aura is on the member
    CHECK(!SeekWall(true, false, true, true, false));    // the Champion needs no wall
    CHECK(!SeekWall(true, false, false, false, false));  // no Champion: no wall to stand behind
    CHECK(!SeekWall(true, false, false, true, true));    // already behind it
}

TEST(toes_tank_holds_the_light_until_a_champion_stands_there)
{
    CHECK(HoldTheLight(true, false, LIGHT_KEEPER_RADIUS + 0.1f));
    CHECK(!HoldTheLight(true, false, LIGHT_KEEPER_RADIUS));
    CHECK(!HoldTheLight(true, true, 30.0f));    // a Champion exists
    CHECK(!HoldTheLight(false, false, 30.0f));  // not the tank's duty
    CHECK(LIGHT_KEEPER_RADIUS < 3.0f);          // the script's champion radius is 3 yards
}

TEST(toes_shrine_members_kill_the_crossbowman_then_return)
{
    CHECK(KillShrineBowman(false, true, false));
    CHECK(!KillShrineBowman(true, true, false));    // healers heal
    CHECK(!KillShrineBowman(false, false, false));
    CHECK(!KillShrineBowman(false, true, true));

    CHECK(ReturnFromShrine(false, true));
    CHECK(!ReturnFromShrine(true, true));    // the crossbowman lives
    CHECK(!ReturnFromShrine(false, false));  // the return point is not lit
}

TEST(toes_tank_takes_a_defensive_when_thrash_is_on_its_target)
{
    CHECK(ThrashDefensive(true, true, true));
    CHECK(!ThrashDefensive(true, false, true));
    CHECK(!ThrashDefensive(true, true, false));
    CHECK(!ThrashDefensive(false, true, true));
}

// --- Ids ------------------------------------------------------------------------------------------------------------

TEST(toes_ids_are_the_ones_of_the_boss_scripts)
{
    // terrace_of_endless_spring.h
    CHECK(NPC_KAOLAN == 60583);
    CHECK(NPC_REGAIL == 60585);
    CHECK(NPC_ASANI == 60586);
    CHECK(NPC_TSULONG == 62442);
    CHECK(NPC_LEI_SHI == 62983);
    CHECK(NPC_SHA_OF_FEAR == 60999);
    CHECK(NPC_EMBODIED_TERROR == 62969);
    CHECK(NPC_FRIGHT_SPAWN == 62977);
    CHECK(NPC_ANIMATED_PROTECTOR == 62995);
    CHECK(NPC_PURE_LIGHT == 60788);
    CHECK(NPC_RETURN_TO_TERRACE == 65736);
    // the script files
    CHECK(NPC_CORRUPTED_WATERS == 60621);
    CHECK(NPC_DEFILED_GROUND == 60906);
    CHECK(NPC_SUNBEAM == 62849);
    // not the 62962 dummy of terrace_of_endless_spring.h that marks where they spawn
    CHECK(NPC_UNSTABLE_SHA == 62919);
    CHECK(SPELL_CLEANSING_WATERS == 117283);
    CHECK(SPELL_LIGHTNING_PRISON == 117436);
    CHECK(SPELL_DREAD_SHADOWS == 122768);
    CHECK(SPELL_SUNBEAM_PROTECTION == 122789);
    CHECK(SPELL_SHA_ACTIVE == 122438);
    CHECK(SPELL_GOLD_ACTIVE == 122453);
    CHECK(SPELL_GET_AWAY == 123461);
    CHECK(SPELL_HIDE == 123244);
    CHECK(SPELL_PROTECT == 123250);
    CHECK(SPELL_BREATH_OF_FEAR == 119414);
    CHECK(SPELL_WALL_OF_LIGHT == 117999);
    CHECK(SPELL_CHAMPION_OF_THE_LIGHT == 117866);
    CHECK(SPELL_OMINOUS_CACKLE == 129147);
    CHECK(SPELL_THRASH == 131996);
}
