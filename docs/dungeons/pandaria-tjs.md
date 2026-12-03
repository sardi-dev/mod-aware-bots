# Temple of the Jade Serpent: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopTjs`. Scripts read from the fork's `home` branch (`src/server/scripts/Pandaria/TempleOfJadeSerpent`);
spell numbers read from the client `SpellEffect.dbc` and `SpellRadius.dbc`; the core cone rule from `Spell::SelectImplicitConeTargets`.
Sources: Wowhead MoP Classic NPC pages (W) and warcraft.wiki.gg boss pages (WK). Verdicts: RIGHT, WRONG, MISSING, NOT IN SCRIPT.
The scripts on `home` are the upstream ones of 2026-10-23 (they replaced the scripts the module was first written against), so a few
module assumptions about the old scripts were stale.

## Wise Mari (56448, `boss_wase_mari`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Corrupted Waters, shadow damage every 0.3 s in the fountain water | 115165 cast by stalker 65393, 115167 filtered by z band and distance (`CorruptedWatersTargetCheck`) | W npc=56448 "inflicting ... Shadow damage every 0.3 seconds on any player standing in the water"; WK "Be sure to not stand in any of the water" | RIGHT | none (z window rule matches the script) |
| Water Bubble: immune, knocks players back | 106062 on Mari for phase 1 | W "making him immune to damage and knocking back players that touch the bubble" | RIGHT | none (Mari is off the target lists while it is up) |
| Call Water: Corrupt Living Water from one of four fountains, four dead end phase 1 | 106526 -> 106462 (entry 56511); `ACTION_LIVING_WATER_DEAD` x4 -> Bubble Burst | W "summons a Corrupt Living Water from one of the four smaller fountains"; "Stage Two ... after the players defeat four Corrupt Living Waters" | RIGHT | BT-899: the east fountain is a navmesh island, its water evades after 5 s (`CREATURE_NOPATH_EVADE_TIME`) and idles at full health; the bots now close in by straight hops (`MopTjsActions.cpp StraightApproach`) |
| Sha Residue puddle where a water dies | 106653, radius 5 (DBC) | W "inflicts ... Shadow damage every second to all players within in the puddle"; WK "Avoid by moving out of the puddle" | RIGHT | none |
| Hydrolance ripples | 106055 cast, aura 106098, pulse 106104 (3.5 yd) every 250 ms at `GetNearPoint2D(tick * 2)`, which adds Mari's 16.5 yd reach | W "inflicting ... damage as it ripples" | WRONG: lane ran 8 to 42 yd from her centre, the pulses cover 16.5 to 28.5 yd | lane now 13 to 32.5 yd (`HYDROLANCE_BODY_REACH`, `HYDROLANCE_LANE_END`) |
| Hydrolance blast "when it explodes" | 250 ms after the aura ends, 106105 (5 yd) at five fixed points of the right or left side (`HydrolanceRightTrigger`, `HydrolanceLeftTrigger`); bottom side 106267 (8 yd) on the lower-pool stalkers 56542 | W "...and ... damage when it explodes" | MISSING: no blast zone, and the lane vanished when the aura ended, the tick before the blast | blast discs for right and left (`SideFromFacing`), zone held 800 ms after the ripples (`BlastStillLive`); bottom is the lower pool, already a Corrupted Waters hazard |
| Bubble Burst: damage and knockback within 10 yd of Mari | 106612 on the fourth water | W "inflicting ... Frost damage and knocking back all enemies within 10 yards" | RIGHT | none (instant, no warning to act on) |
| Wash Away: rotating spout, knockback, deadly | 106331 aura, 106334 every 250 ms, Mari turns PI/40 per tick (18 deg/s), target type 110 is a core cone of PI/2 (+-45 deg), 60 yd; no height filter in the script | W "creating a rotating spout of water in front of him that inflicts ... damage and knocks back all players"; WK "move in a clockwise circle" | WRONG: beam taken as 12 degrees wide (retail cone angle, which the core ignores) with a "dry above 174.7" exemption the script no longer has | half angle = 45 deg + 0.6 s of turn (`WashAwayHalfAngle`), height exemption removed |

Counts: RIGHT 5, WRONG 2, MISSING 1, NOT IN SCRIPT 0.

## Lorewalker Stonestep (56843, `boss_lorewalker_stonestep`, tale picked at random)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Trial of the Yaungol: Intensity stacks on the one attacked, Ultimate Power at 10 (15 s immune), Dissipation on the one ignored | `spell_tjs_intensity` 113316 (stacks 113315, 113309, 113379) | W "Upon reaching 10 stacks, this entity gains Ultimate Power and immunity to all damaging effects for 15 sec"; WK "Switch immediately if your target has the Intensity debuff", "when stacks pass 6" | RIGHT | none (exclusion at 6 stacks and above the other, immune one excluded) |
| Agony on the victim | 114571 every 2 s | W "Agony ... inflicting ... Shadow damage" | RIGHT | none (tank holds both) |
| Champion of the Five Suns: each dead Sun brings a Haunting Sha | `npc_haunting_sha`, 114646 Haunting Gaze every 2 s | W "Each defeated sun summons a Haunting Sha" | RIGHT | none |
| Sunfire Rays on a random player | 107223 every 2 to 5 s per Sun | W "burns a random player" | RIGHT | none (random target, no ground shape) |
| Zao corrupted, Hellfire Arrows on random enemies, kill Zao | 113017 every 3 s | W "Zao shoots madly at his perceived enemies"; WK "Players must kill Zao to cleanse him" | RIGHT | none |
| Number of Suns to kill | script needs five Haunting Sha dead (`DATA_SUN_STATE` == 5, instance :243-245) | WK "Players defeat four of the five suns", "After the fourth Haunting Sha is defeated" | NOT IN SCRIPT (server differs from the source) | none; listed for the lead |

Counts: RIGHT 5, WRONG 0, MISSING 0, NOT IN SCRIPT 1 (a source difference).

## Liu Flameheart (56732, `boss_liu_flameheart`, Yu'lon 56762)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Serpent Strike, Kick (8 yd), Wave | 106823, 106856, wave triggers 56789 (106938, 3 yd, moves 11.5 yd/s after 1.5 s) | W "Serpent Waves inflict ... Fire damage to all players they impact"; WK "resembles the Ragnaros fight, with the wave-of-fire mechanic" | RIGHT | none (wave lane 3 yd half width, 16 yd ahead) |
| Jade Serpent Strike absorbs healing, Kick knocks back, Jade Wave leaves fire | 106841, 106864 (script knocks back players within 10 yd), 107053, stalker 56893 each second via 107103 | W "absorbs up to 100000 healing received by the target"; "leave a trail of Fire in their wake" | MISSING: the fire trail was not avoided | see Jade Fire below |
| Phase 3, Liu untargetable, Yu'lon fought | 106895 summon, Yu'lon health 30 %, her death breathes on Liu | W "she enters a trance ... summoning the spirit of Yu'lon" | RIGHT | none (`YulonSwitch`) |
| Jade Fire pool under a random player | 107045 -> missile 107098 -> stalker 56893 -> 107108 -> 107110 (3.5 yd, every second, five seconds) | W "creating a pool of Jade Fire at their location ... every second to players within the flames" | MISSING | circle of 3.5 yd round every live stalker 56893 (`JADE_FIRE_RADIUS`) |
| Jade Dragon Strike, Mirror Image (named in the task) | not cast anywhere in the script | not on W or WK | NOT IN SCRIPT | none |

Counts: RIGHT 3, WRONG 0, MISSING 2 (one cause), NOT IN SCRIPT 1.

## Sha of Doubt (56439, `boss_sha_of_doubt`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Bounds of Reality: immune while a figment lives | 117665 at 8 to 12 s then every 60 s; aura removed when the last figment dies | WK "The Sha is invulnerable while at least one figment of doubt is alive" | RIGHT | none (Sha excluded from the target lists) |
| Figment of Doubt per player, bursts at full Gathering Doubt | 106936 on every living player, figment 56792 (faction 14), 117570 adds a stack of 117571 each second, 30 stacks: 106112 on all players (200 yd) and heals the Sha | W "When completely infused with energy, the Figment explodes and inflicts ... Shadow damage and heals the Sha of Doubt" | MISSING: nothing sent the group at the figments, so they burst for the group | non-healers attack the figment closest to bursting, one on a healer first (`FigmentFocus`, `FigmentScore`, trigger "mop tjs figment") |
| Touch of Nothingness | 106113 every 30 s, ticks 106228 (6 yd) on the carrier's neighbours | W "periodically deals ... Shadow damage to nearby players every 2 seconds" | RIGHT | none (6 yd circles round the carrier) |
| Wither Will on random players | 106736 every 4 to 7 s | W "withers the will of 2 random players" | RIGHT | none (no ground shape) |

Counts: RIGHT 3, WRONG 0, MISSING 1, NOT IN SCRIPT 0.

## Totals

RIGHT 16, WRONG 2, MISSING 4 (three causes: Hydrolance blast, Jade Fire, figments), NOT IN SCRIPT 2.

## Heroic only

Every number rises (WK table: Agony 25,000 to 50,000, Sunfire Rays 10,000 to 30,000, Haunting Gaze 25,000 to 50,000, Hellfire Arrows
30,000 to 52,000). The spells and shapes are the same ids, so no separate rule.

## Not verified

- The entry of the Corrupt Droplet that spell 106762 summons (module uses 62358; the world DB also has 56658 and 62360). The
  spell data is not in the world DB and the summon effect lives in the client data only.
- The ripple aura length (module: 1.75 s, seven pulses) was taken from the earlier comments, not re-read from `Spell.dbc` durations.
- The running binary was assumed to be built from `home`.
