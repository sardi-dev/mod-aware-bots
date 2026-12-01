# Mogu'shan Palace: strategy audit (2026-12-01)

Scope: `src/strategy/dungeons/MopMsp`. Scripts from the fork's `home` branch (`src/server/scripts/Pandaria/MogushanPalace`);
spell numbers from the client `SpellEffect.dbc` and `SpellRadius.dbc`. Sources: Wowhead MoP Classic NPC pages (W) and
warcraft.wiki.gg pages (WK: Trial of the King, Gekkan, Xin the Weaponmaster). The cone rule of this core (45 degrees to each
side for every cone-target spell) is explained in `pandaria-ssb.md`.

Trial of the King structure in the script: Ming, Kuai and Haiyan each fight until 10 percent health (`HandleTrialDamage`
clamps the damage, the boss retires and the next one enters), so no single boss is killed outright.

## Trial of the King

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Kuai: Shockwave, cone launched into the air, picks a player | 119922 + growing copies 119929 (20 yd), 119931 (40), 119932 (50), 119933 (60), target type 110 (core cone), Kuai locked on the pick by `PrepareChanneledCast` | W "sends a shockwave along the ground in front of him ... launches any player hit into the air"; WK "Dodge the Shockwave" | WRONG: avoided as a 30 degree cone, the core hits 45 degrees each side | half angle `MopMspPolicy::SHOCKWAVE_HALF_ANGLE` (45 degrees + 0.15 rad) |
| Kuai: Mu'Shiba's Ravage on a random player | 119946 -> 119948, 10 s | W "Defeating Mu'Shiba ends this effect early"; WK "Ignore Mu'Shiba throughout and focus on Kuai" | RIGHT for the target rule (Mu'Shiba excluded as the page says); the heal side is MISSING (below) | none |
| Ming: Lightning Bolt on the tank, interruptible | 123654 (the fork's id; W lists 96891) every 5 to 6 s | W "inflicts ... Nature damage to his current target"; WK "Interruptible" | RIGHT | none (interrupt rule on 123654) |
| Ming: Whirling Dervish | 119981 summons 61626, aura 119982 ticking 119994 (8 yd, knockback) | W "randomly moves around the arena ... knocking back all players in its path" | RIGHT | none (8.5 yd clearance) |
| Ming: Magnetic Field | 120100 aura, pulls every 0.5 s at 10 then 20 then 40 yd (`spell_magnetic_field`), 120101 (10 yd, damage every second) | W "pulls nearby creatures into its vortex ... Nature damage every 1 sec." | NOT AVOIDABLE by position (the pull grows to 40 yd); heal check only | none; stays listed as not covered |
| Haiyan: Conflagrate on a random player, jumps on end | 120167 -> 120160, 5 s, 120165 (5 yd) puts the aura on players | W "When Conflagrate ends, the flames jump to any nearby creature"; WK "to a nearby creature" | WRONG: keeps 9 yd from the carrier, the spread is 5 yd | clearance `CONFLAGRATE_CLEAR_RADIUS` (5.5 yd) |
| Haiyan: Meteor, damage shared by everyone in the area | 120194 -> 120195, 4 s, 120196 (10 yd), damage / players hit (`spell_haiyan_meteor`) | W "inflicts 800000 Fire damage in a 10 yard radius divided evenly among all players in the area of effect" | RIGHT | none (group stacks on the target) |
| Haiyan: Traumatic Blow, 50 percent less healing for 5 s | 123655 every 20 s | W "The victim receives 50% less healing for the next 5 sec." | NOT A BOT RULE (tank cooldown / swap); healer MISSING (below) | none |

Counts: RIGHT 4, WRONG 2, MISSING 1 (the Ravage heal priority, no edit here), NOT IN SCRIPT 0, not avoidable 1.

## Gekkan (61243, `boss_gekkan`) and his four Glintrok

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Cleansing Flame, raid heal, interruptible | Oracle 61339, 118940, 4 s cast every 25 s | W "heals all allies within 60 yards ... interruptible" | RIGHT | none (first interrupt, Oracle first in the focus order) |
| Hex of Lethargy, interruptible, stacking | Hexxer 61340, 118903 every 20 s | W "reducing spell casting speed ... interruptible and magic-dispellable" | RIGHT | none (second interrupt) |
| Iron Protector, damage reduction near Ironhide | Ironhide 61337, 118958 on itself | W "reduces the damage taken by allies within 5 yards by 70%" | RIGHT | none (killed last in the order, after the healer and caster) |
| Shank, stun | Skulker 61338, 118963 every 7 s | W "inflicting 150% weapon damage and stunning the target for 5 sec" | RIGHT | none |
| Reckless Inspiration on a subordinate, on Gekkan when one dies | 118988 / 129262 every 15 to 21 s | W "increasing haste by 40% and rendering them immune to long duration crowd control effects" | RIGHT | none (no rule needed) |
| Heal, Ricochet, Smoke Bomb, Mender, Flame Spout (named in the task) | none of them is cast in the script or listed on W / WK | not on W or WK | NOT IN SCRIPT | none |

Counts: RIGHT 5, WRONG 0, MISSING 0, NOT IN SCRIPT 1.

## Xin the Weaponmaster (61398, `boss_xin_the_weaponmaster`)

| Mechanic | Script | Source | Verdict | Change |
|---|---|---|---|---|
| Ground Slam, 30 yd cone on the tank, armor -25 percent stacking | 119684, target type 104, 3.5 s | W "Xin slams the ground in front of him"; WK "Move behind or to the side of Xin" | RIGHT | none (45 degrees each side, victim stays) |
| Circle of Flame | ring trigger 61499, 119541 / 119544, explosion 119590 (6 yd) | W "The staff circles a random enemy in flame, detonating once the circle completes"; WK "Move out of the area where the circle appears" | RIGHT | none (10.5 yd clearance) |
| Whirlwinding Axes | animated axe 61451 roams, 119373 ticks 119374 (6 yd, knockback) | W "These axes inflict ... Physical damage to enemies within 6 yards, knocking them back" | WRONG (small): clearance kept 9.5 yd, the damage radius is 6 | fallback radius `AXE_WHIRL_RADIUS` (6 yd + 1.5) |
| Inciting Roar, damage to everyone | 122959 every 30 s | W "inflicting ... damage to all enemies" | RIGHT | none (raid damage, no position) |
| Blade Trap at 66 percent | 124531 / 124534 -> 119315 and trigger blades along fixed trigger lines | W "stream of blades ... every 0.5 sec. to those caught in the path"; WK "Stand on a parallel section of the room and stay still" | MISSING: the lines come from world trigger placement, not read here | none; listed for the lead |
| Death From Above (crossbows) at 33 percent | 120143 -> 120142 on a random player every second | W "mounted crossbows ... on a random player every 1 sec." | RIGHT (no position to avoid, healer check) | none |
| Healer leash to the tank | module rule | WK "keep up the heals till the last breath" | RIGHT | none |

Counts: RIGHT 5, WRONG 1, MISSING 1, NOT IN SCRIPT 0.

## Totals

RIGHT 14, WRONG 4 (three causes: cone width, Conflagrate radius, axe radius), MISSING 3 (Ravage heal priority, Blade Trap lines,
Magnetic Field), NOT IN SCRIPT 1.

## Heroic only

Numbers rise (WK: Ground Slam 100,000 to 150,000, Circle of Flame 80,000 to 120,000, Whirlwinding Axes 60,000 to 80,000, Blade Trap
30,000 to 50,000). Same ids and shapes.

## Not verified

- The picked player of Shockwave is chosen by the script's target filter; the cone follows Kuai's facing, which the module reads.
- Whether Mu'Shiba's Ravage is fatal on normal: 27,000 a second for 10 s (WK) against a bot's health was not measured.
- The Blade Trap and crossbow trigger positions (world DB, not read in this pass).
- The running binary was assumed to be built from `home`.
