# Terrace of Endless Spring - strategy fact sheet

Strategy `mop-toes` (map 996), normal 10 and 25 players. The heroic difficulties and the raid finder are not covered:
`PlayerbotAI::ApplyInstanceStrategies` adds the strategy on difficulty 3 and 4 only (`ToESPolicy::NormalDifficulty`).

Every mechanic follows checked sources (owner rule of 2026-12-01). The sources, in this order:

1. **Guides**: the facts checked on Wowhead MoP Classic (NPC pages) and warcraft.wiki.gg on 2026-12-01.
2. **Script**: the SkyFire 5.4.8 boss scripts, folder `src/server/scripts/Pandaria/TerraceOfEndlessSpring/` (`boss_protectors_of_the_endless.cpp`, `boss_tsulong.cpp`, `boss_lei_shi.cpp`,
   `boss_sha_of_fear.cpp`, `instance_terrace_of_endless_spring.cpp`, `terrace_of_endless_spring.h`).
3. **Data**: the server's 5.4.8 `Spell.dbc` (names, radii, dispel types, durations) and `creature_template` (names and
   script names), read on 2026-12-01.

A mechanic the script does not cast has no rule (see "Left out"). The decisions are in `src/Utils/ToESPolicy.h`, with
their unit tests in `tests/test_toes_policy.cpp`; the strategy is in `src/strategy/raids/ToES/`.

Bot rule for every raid (design decision 0016, `docs/raids.md`): bots play like players. They walk, pick targets and
cast; no auras are added or removed, nothing teleports, no triggered casts. A rule reads what a player sees: a unit
near it, a bar, a buff icon, a beam on the ground. The one rule that reads a hidden unit (Lei Shi while she hides)
reads it only within the range at which the clues show.

The multipliers: each stops only the actions aimed at the protected target, or the one kind of movement the rule
forbids. Heals, cleanses, interrupts and actions on other targets pass. One of them (`toes focus`) holds the stock
"assist the tank" choice off a damage dealer while a rule below names a target for it, so the tank's target does not
undo the kill order; with no named target the stock choice works as before.

## Protectors of the Endless

| Mechanic | Rule | Script id | Source | Where |
|---|---|---|---|---|
| Kill order | Damage dealers attack Protector Kaolan, then Elder Regail, then Elder Asani. A death heals the others in full and buffs them, so damage on the others is wasted. | 60583, 60585, 60586 | Guides; `boss_protectors_of_the_endless.cpp:522` (`SetFullHealth` on the first death) and `:850` | `NextProtector`, `FocusProtector`; trigger and action `toes protector order` |
| Corrupted Waters | Damage dealers kill the globe first (it gives the protectors 75 percent attack and cast speed while it lives) and stand within 14 yd of it so the Purified aura of its death reaches them. The guides say 20 yd; `Spell.dbc` 117235 reaches 15 yd; the bots keep to the smaller. | 60621; aura 117217; Purified 117235 | Guides; script `:1381` (`npc_corrupting_waters`, `:1399` casts Purified on death) | `FocusCorruptedWaters`, `StandByWaters`; `toes corrupted waters`, `toes waters stand` |
| Cleansing Waters | A bot with a spell that removes a magic buff from an enemy (Purge, Dispel Magic, Spellsteal, Tranquilizing Shot) removes the buff from the protector at once; one bot per global cooldown takes the turn. | 60646 (untargetable globe); buff 117283 | Guides; script `:1332`; `Spell.dbc` 117283 is dispel type magic, radius 3.5 yd | `DispelCleansingWaters`, `DispelTurnReady`; `toes cleansing waters` |
| Lightning Prison | Healers dispel the stun, but only while nobody needs a heal (a lower priority than heals). The stock party dispel of the same stun waits behind the heals too. | 111850 (cast), 117436 (stun) | Guides; script `:1815` (`spell_lightning_prison`: never a tank, 2 targets in 10, 3 in 25); `Spell.dbc` 117436 is dispel type magic | `DispelLightningPrison`, `BlockPrisonDispel`; `toes lightning prison`, multiplier `toes prison dispel order` |
| Defiled Ground | A member inside the circle, or within 1.5 yd of its edge, walks out. Only while a ground is near. | 60906 ("Fissure" in `creature_template`); area aura 118091 | Guides; script `:1285` (`npc_defiled_ground`); `Spell.dbc` 117988 and 118091 radius 4.5 yd | `LeaveDefiledGround`; `toes defiled ground` |
| Area attacks near a dying protector | Once any protector is below 20 percent, no area attack aimed where two or more protectors stand within 10 yd. | (any area spell) | Guides | `BlockProtectorAoe`; multiplier `toes protector aoe` |

## Tsulong

| Mechanic | Rule | Script id | Source | Where |
|---|---|---|---|---|
| Phase | Night or day is read from the aura on Tsulong, as a player reads his model. | aura 122438 (night), 122453 (day) | `boss_tsulong.cpp:51`, `:55`; `SetPhase` casts them | `PhaseOf` |
| Sunbeam at night | A member steps into the Sunbeam when its Dread Shadows stacks reach 8 and at most two others stand in it, and steps out once the stacks are gone. The tank that holds Tsulong stays; the tank without aggro uses the beam. The 8 is a bot constant: the guides say "high". | 62849; Dread Shadows 122768; protection 122789 | Guides; `boss_tsulong.cpp:799` (`npc_sunbeam`: the scale is the radius and shrinks 0.2 in 10 and 0.1 in 25 per member), `:1167` (`spell_sunbeam_aura` removes the debuff); `Spell.dbc` 122768 stacks to 100 | `EnterSunbeam`, `LeaveSunbeam`, `InsideBeam`; `toes sunbeam enter`, `toes sunbeam leave` |
| Unstable Sha | Damage dealers kill the one closest to Tsulong before anything else. | 62919 (62962 is only the spawn marker) | Guides; `:976` (`npc_unstable_sha`: rides Tsulong at 5.5 yd, by day it hurts him); `Spell.dbc` 122954 | `FocusUnstableSha`; `toes unstable sha` |
| Embodied Terror, Fright Spawns | Damage dealers hit the Fright Spawns, then the Embodied Terror, only while no Unstable Sha is up. The bot main tank (else the first bot assist tank) picks the Terror up and walks it 20 yd in front of Tsulong. | 62969, 62977 | Guides; `:830` (`npc_embodied_terror`: its death casts Tiny Terror, five spawns), `:931` (`npc_fright_spawn`) | `FocusTerror`, `PickUpTerror`, `MoveTerror`; `toes terror kill`, `toes terror tank` |
| Day: healing | Healers stand 16 yd in front of Tsulong (moving only when more than 8 yd off the spot) and heal him with quick heals. A member at critical health comes first: the rule is off while one exists, so the stock heals take that member. | aura 122453; Sun Breath 122855 | Guides; `:331` (`HealReceived`: one heal restores at most 5 percent, a defeat above 99 percent); `:727` (Sun Breath goes along his orientation) | `StandInFront`, `HealTsulong`; `toes day stand`, `toes day heal` |
| Day: no damage on him | No harmful action is aimed at Tsulong while the day aura is on him. | aura 122453 | Guides; `:307` (`DamageTaken`: a lethal hit by day ends the fight) | `BlockDayHarm`; multiplier `toes day harm` |

## Lei Shi

| Mechanic | Rule | Script id | Source | Where |
|---|---|---|---|---|
| Get Away! | While she has the aura every member walks towards her (melee to 5 yd, others to 20 yd) and keeps attacking; the stock retreat and spread movements stop. | 123461 | Guides; `boss_lei_shi.cpp:37`, `:1237` (`spell_get_away_dmg`: damage halves for a member that moves forward facing her), `:345` (`DamageTaken`: 4 percent of her health ends the aura) | `AdvanceOnLeiShi`; `toes get away`, multiplier `toes get away` |
| Hide | Members spread (8 yd) while she is hidden. A member within 10 yd of her spot uses an area attack on it; farther members never read her position and never walk straight to her. Single-target harm aimed at her is blocked; an area attack from a member within 10 yd passes. | 123244; hidden unit 63099 | Guides; `:34`, `:1185` (`spell_hide`: she goes to one of four spots, unselectable), `:483` (damage hits on her count down Hide) | `SeesHideClues`, `SpreadWhileHidden`, `AreaAttackHiddenSpot`, `BlockHiddenHarm`; `toes hide spread`, `toes hide area`, multiplier `toes hidden lei shi` |
| Protect | While she has Protect, damage dealers kill the weakest active Animated Protector (the death of any one ends Protect). With two tanks the shield number (from her health: 80, 60, 40, 20 percent) says which tank picks the protectors up and which holds her: the second tank at the first and third shield, the main tank at the second and fourth. | 123250; 62995 | Guides; `:39`, `:519` (activation), `:833` (`npc_animated_protector`) | `ProtectNumber`, `TankOnProtectors`, `TankOnLeiShi`, `FocusProtectorOfShield`; `toes protect dps`, `toes protect tank` |

## Sha of Fear

| Mechanic | Rule | Script id | Source | Where |
|---|---|---|---|---|
| Breath of Fear and the Wall of Light | With the boss's energy bar at 85 percent or more, a member that lacks the wall's aura and is not the Champion steps to a spot 8 yd behind the Pure Light, on the line from the boss through the light. Breath of Fear is an instant cast, so the bar is the cue a player has. Only while a Champion of the Light exists. | 119414; wall buff 117999; Champion 117866; Pure Light 60788 | Guides; `boss_sha_of_fear.cpp:17`, `:1056` (`npc_pure_light_terrace`: a 60 degree arc behind the light), `:1426` (`spell_breath_of_fear`); `Spell.dbc` 119414 has no cast time | `BreathNear`, `SeekWall`, `BehindWall`, `WallSpot`; `toes breath wall` |
| Light keeper (added from the script) | With no Champion of the Light, the bot main tank (else the first bot assist tank) walks to the Pure Light so the wall exists. Not one of the four checked facts: the owner decides whether it stays. | 117866, 60788 | `:1342` (`spell_champion_of_light`: the member within 3 yd of the light becomes the Champion), `:955` (the boss attacks the Champion) | `HoldTheLight`; `toes light keeper` |
| Ominous Cackle shrines | A member that is not a healer and sees a shrine's crossbowman kills it; once it is dead the member walks to the lit return point and clicks it. | 129147; crossbowmen 61038, 61042, 61046; return point 65736 | Guides; `:1697` (`npc_sha_of_fear_bowman`), `:498` (`GetAvailablePandaAndSummon`), `:229` (flight paths); `Spell.dbc` 129147 lasts 15 s | `KillShrineBowman`, `ReturnFromShrine`; `toes shrine bowman`, `toes shrine return` |
| Thrash | A tank that the boss targets takes a defensive (Shield Block, Divine Protection, Icebound Fortitude, Savage Defense or Fortifying Brew, whichever its class has) while the boss has the Thrash aura. | 131996 | Guides; `:18`, `:793` (`DamageDealt`: the third hit adds extra attacks) | `ThrashDefensive`; `toes thrash` |

## Ids checked

Each id was read in the script file named; creature names and script names in `creature_template`, spell names in the
server's `Spell.dbc` (2026-12-01). One id of the first draft was wrong: the Unstable Sha is 62919, not the 62962 of the
header (`NPC_UNSTABLE_SHA_TARGET`, a marker where they spawn).

| Id | Name | Spell.dbc name | Script |
|---|---|---|---|
| 60583 | Protector Kaolan | (creature) | `terrace_of_endless_spring.h:72` |
| 60585 | Ancient (Elder) Regail | (creature) | `terrace_of_endless_spring.h:71` |
| 60586 | Ancient (Elder) Asani | (creature) | `terrace_of_endless_spring.h:70` |
| 60621 | Corrupting Waters (Corrupted Waters globe) | (creature) | `boss_protectors_of_the_endless.cpp:1381` |
| 60646 | Cleansing Water (heal globe, untargetable) | (creature) | `boss_protectors_of_the_endless.cpp:1332` |
| 60906 | Defiled Ground | (creature) | `terrace_of_endless_spring.h:73` |
| 117283 | Cleansing Waters (buff on a protector) | Cleansing Waters | `boss_protectors_of_the_endless.cpp:55` |
| 117235 | Purified | Purified | `boss_protectors_of_the_endless.cpp:58` |
| 117217 | Corrupted Waters (aura of the globe) | Corrupted Waters | `boss_protectors_of_the_endless.cpp:57` |
| 111850 | Lightning Prison (cast) | Lightning Prison | `boss_protectors_of_the_endless.cpp:36` |
| 117436 | Lightning Prison (stun) | Lightning Prison | `boss_protectors_of_the_endless.cpp:37` |
| 118091 | Defiled Ground (area aura) | Defiled Ground | `boss_protectors_of_the_endless.cpp:31` |
| 62442 | Tsulong | (creature) | `terrace_of_endless_spring.h:79` |
| 62849 | Sunbeam | (creature) | `boss_tsulong.cpp:112` |
| 62919 | Unstable Sha (the creature that is summoned) | (creature) | `boss_tsulong.cpp:976` (`npc_unstable_sha`); `creature_template` ScriptName; `Spell.dbc` 122954 Summon Unstable Sha |
| 62962 | Unstable Sha Target (spawn marker, not used by the bots) | (creature) | `terrace_of_endless_spring.h:82` |
| 62969 | Embodied Terror | (creature) | `terrace_of_endless_spring.h:80` |
| 62977 | Fright Spawn | (creature) | `terrace_of_endless_spring.h:84` |
| 122768 | Dread Shadows (debuff) | Dread Shadows | `boss_tsulong.cpp:44` |
| 122789 | Sunbeam (protection aura) | Sunbeam | `boss_tsulong.cpp:46` |
| 122438 | Sha Active (night) | Sha Active | `boss_tsulong.cpp:51` |
| 122453 | Gold Active (day) | Gold Active | `boss_tsulong.cpp:55` |
| 62983 | Lei Shi | (creature) | `terrace_of_endless_spring.h:87` |
| 62995 | Animated Protector | (creature) | `terrace_of_endless_spring.h:88` |
| 63099 | Lei Shi (hidden) | (creature) | `terrace_of_endless_spring.h:89` |
| 123461 | Get Away! | Get Away! | `boss_lei_shi.cpp:37` |
| 123244 | Hide | Hide | `boss_lei_shi.cpp:34` |
| 123250 | Protect | Protect | `boss_lei_shi.cpp:39` |
| 60999 | Sha of Fear | (creature) | `terrace_of_endless_spring.h:92` |
| 60788 | Pure Light (terrace) | (creature) | `terrace_of_endless_spring.h:93` |
| 61038 | Yang Guoshi | (creature) | `boss_sha_of_fear.cpp:112` |
| 61046 | Jinlun Kun | (creature) | `boss_sha_of_fear.cpp:113` |
| 61042 | Cheng Kang | (creature) | `boss_sha_of_fear.cpp:114` |
| 65736 | Return to Terrace | (creature) | `terrace_of_endless_spring.h:95` |
| 119414 | Breath of Fear | Breath of Fear | `boss_sha_of_fear.cpp:17` |
| 117999 | Wall of Light (buff) | Wall of Light | `boss_sha_of_fear.cpp:60` |
| 117866 | Champion of the Light (aura) | Champion of the Light | `boss_sha_of_fear.cpp:56` |
| 129147 | Ominous Cackle | Ominous Cackle | `boss_sha_of_fear.cpp:26` |
| 131996 | Thrash | Thrash | `boss_sha_of_fear.cpp:18` |

## Left out (no checked rule)

The script casts these; the four checked facts name no rule for them, so the bots have none.

- **Protectors**: Touch of Sha (117519, Kaolan, a random non-tank), Lightning Storm (118077 and its waves, Regail after
  the first death), Overwhelming Corruption (117351 after the second death), Expel Corruption (Kaolan), Water Bolt and
  Lightning Bolt (random targets).
- **Tsulong**: Nightmares (122775 on the farthest members; the script exposes no spawn, only an aura on the target, so
  there is no "moment after the spawn" to read), Shadow Breath (122752), Terrorize (123011), Unstable Bolt (122881),
  the Enchanted Plant (an achievement object, no fight mechanic).
- **Lei Shi**: Spray (123121, frontal; the stock tank facing stays and there is no stack swap rule), the Parasitoid
  Sha (64346) and Parasitic Clutch (125652), the Corrupted Protector (63275), Afraid (123181).
- **Sha of Fear**: Eerie Skull (119519), Reaching Attack (119775), Terror Spawns (61034), Penetrating Bolt, Death
  Blossom (119888), Dread Spray, the Sha Globe.
- **Heroic only** (out of scope): the Minion of Fear controller, the Dread Expanse and everything after 66 percent,
  Dark of Night and Light of Day, Scary Fog and the Reflection of Lei Shi.

## Deviations from the checked facts

- Corrupted Waters: the fact says 20 yd for the Purified aura, `Spell.dbc` 117235 has 15 yd; the bots use 14.
- Sunbeam: "stacks are high" is 8 (`DREAD_STACKS_ENTER`); no source gives a number.
- Breath of Fear: the fact says "during Breath of Fear"; the spell is instant, so the cue is the boss's energy at 85
  percent (`BREATH_ENERGY_CUE_PCT`).
- Protect: the owner's wording is "the two tanks taunt off each other at each Protect". How the jobs divide between
  the shields (second tank on the odd ones) is a bot choice; a group with one tank does not swap.
- The light keeper is not one of the four facts.
