# Shado-Pan Monastery: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopSpm`. Scripts from the fork's `home` branch (`src/server/scripts/Pandaria/ShadopanMonastery`);
spell numbers from the client `SpellEffect.dbc` and `SpellRadius.dbc`. Sources: Wowhead MoP Classic NPC pages (W) and
warcraft.wiki.gg pages (WK: Gu Cloudstrike, Master Snowdrift (tactics), Sha of Violence, Taran Zhu (tactics)). The cone rule of
this core (45 degrees to each side for every cone-target spell, target types 24, 59, 60, 104, 110, 129) is in `pandaria-ssb.md`.

## Gu Cloudstrike (56747, `boss_gu_cloudstrike`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Invoke Lightning on a random player, splash | 106984 (2 s cast), 107202 (5 yd) | WK "Hits a random player ... plus ... to players within 5 yards of the target" | RIGHT | none |
| Static Field, 15 s pool, damage every second within 9 yd | stalker 56803, 106941 -> 128889 (9 yd) | WK "The field persists for 15 sec, dealing ... every second"; "leave Static Fields" | RIGHT | none (9 yd circle on the stalker) |
| Phase 2: Charging Soul, Gu immune, serpent attackable | 110945 on Gu | WK "Gu is immune, and the Serpent becomes attackable" | RIGHT | none (Gu excluded, serpent is the target) |
| Lightning Breath, cone | 102573 aura ticking 102572 every 500 ms, target type 110, 80 yd, the serpent faces its victim | WK "A 45 cone"; "Watch out for its cone breath" | WRONG: avoided as 34 degrees each side, the core hits 45 | `MopSpmPolicy::LIGHTNING_BREATH_HALF_ANGLE` (45 degrees + 0.15 rad) |
| Magnetic Shroud in phase 2: absorbs healing and ticks, the overload heals players within 20 yd | 107140, overload 107174 (`boss_gu_cloudstrike.cpp`) | WK "group close together so the Shroud overload heals everyone" | MISSING: no rule gathers the group while the serpent is attackable | none; needs a gather rule that does not fight the cone avoidance, listed for the lead |

Counts: RIGHT 3, WRONG 1, MISSING 1, NOT IN SCRIPT 0.

## Master Snowdrift (56541, `boss_master_snowdrift`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Fists of Fury, cone in front, locked on the victim | 106853, 106854 every 500 ms, target type 129, 10 yd | W "inflicts ... Fire damage on any player in front of Master Snowdrift"; WK "move out of the way" | WRONG: avoided as 42 degrees each side | `MopSpmPolicy::FISTS_HALF_ANGLE` (45 degrees + 0.15 rad) |
| Tornado Kick, knockback within 8 yd | 106434 -> 106433 (8 yd) | W "knocks back any player within the Tornado" | RIGHT | none |
| Ball of Fire spheres | 113760 summons 59225, flies straight | W "inflicting ... Fire damage to all players in its path" | RIGHT | none (lane ahead of each sphere) |
| Tornado Slam / Chase Down on one player | 118961 fixate, 106330 / 106345 | W "chases one random player and performs this if he catches them" | RIGHT | none (the fixated bot kites) |
| Parry Stance: attacks miss and are answered | 106454 / 106844, Quivering Palm 106422, Flying Kick 106439 | W "Any attacks made against Master Snowdrift miss and cause him to retaliate"; WK "stop all damage" | WRONG: the multiplier held every harmful spell and every cure or interrupt cast, aimed at him or not, and the stop action dropped any cast in progress, heals included | the multiplier holds only harmful actions aimed at him (`BlockParryHit`); the stop acts only on a swing at him or a harmful cast at him (`StopSwingForParry`, `StopCastForParry`) |
| Flying Snow whirl, Fragrant Lotus spheres | 106646 -> 106645 (3 yd) | WK "Flying Snow uses whirlwind attacks that everyone, including the tank, should avoid" | RIGHT | none |

Counts: RIGHT 4, WRONG 2, MISSING 0, NOT IN SCRIPT 0.

## Sha of Violence (56719, `boss_sha_of_violence`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Smoke Blades (crit -100 percent for the hit players), Parting Smoke window | 106826 / 106827, 127576 every 25 to 35 s | WK "reducing the critical strike chance of affected targets by 100%" | RIGHT (no ground shape) | none |
| Sha Spike on a random place, knockback | 106871 every 10 to 20 s | WK "happens quick at anytime, so dodge if possible" | RIGHT: instant, no warning to act on | none |
| Disorienting Smash, confusion until damaged | 106872 every 13 s | WK "Any damage caused will remove the effect" | RIGHT (healer heal, no rule) | none |
| Enrage at low health, dispel | 130196, dispel type 9 (Enrage) in `SpellCategories.dbc` | WK "Dispel Enrage when it is cast" | RIGHT: the hunter class strategy already dispels an Enrage on the target (`TargetRemoveEnrageTrigger`, Tranquilizing Shot); the druid Soothe has no rule | none |
| Explosive Fury, Ethereal Claws (Eminence), Shadowy Claw (named in the task) | Sha Blast 110117, Sha Flay 110119, Explosion 106966 on the death adds only | not on W or WK | NOT IN SCRIPT as boss mechanics | none |

Counts: RIGHT 4, WRONG 0, MISSING 0, NOT IN SCRIPT 1.

## Taran Zhu (56884, `boss_taran_zhu`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Ring of Malice, the middle is safe, 15 s | 131521 -> 131522 (15 yd, spared within 8.5 yd, `spell_taran_zhu_ring_of_malice`) | W "The ring inflicts ... damage every 0.5 sec. to enemies it touches"; WK "Avoid the Ring of Malice", "Kite the boss" | RIGHT | none (ring 8.5 to 15 yd avoided) |
| Hatred, Haze of Hate at 100, Meditate clears | 107087, 107200 (extra action button) | WK "When you get Haze of Hate, Meditate immediately" | RIGHT | none (Meditate rule) |
| Gripping Hatred, Grip of Hate pull after 10 s | npc 59804, 115002 / 115010, 3 a wave | WK "Kill each Gripping Hatred as soon as it spawns" | RIGHT | none (skull on them) |
| Rising Hate channel, interruptible, raises Hatred | 107356 every 10 to 15 s (`EVENT_RISING_HATE`) | WK "The channel steadily raises group Hatred and should be interrupted"; W 107357 | MISSING: no interrupt rule (the channel data carries the interrupt bit: `ChannelInterruptFlags` 0x3c3c in `SpellInterrupts.dbc`) | interrupt rule through `MopDungeon::InterruptGate`, only while he channels it (`InterruptRisingHate`) |
| Sha Blast on the tank, knockback | 114999 every few seconds | W "It can only be used while Ring of Malice is active" | RIGHT (no rule needed: the ring avoidance already keeps the tank out of the ring) | none |

Counts: RIGHT 4, WRONG 0, MISSING 1, NOT IN SCRIPT 0.

## Totals

RIGHT 15, WRONG 3, MISSING 2 (Rising Hate interrupt: fixed here; Magnetic Shroud grouping: open), NOT IN SCRIPT 1.

## Heroic only

Taran Zhu: "Normal and Heroic use the same abilities, and Heroic only increases damage" (WK). Other bosses: the same ids.

## Not verified

- Whether Rising Hate stops at once when interrupted (the channel's aura ticks are scripted per second); the rule fires only
  while he channels it.
- Snowdrift's three stages are health-driven in the script; the order was not replayed.
- The running binary was assumed to be built from `home`.
