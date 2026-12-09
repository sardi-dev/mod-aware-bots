# Known issues and tech debt

## Bug Squad (2026-12-09)

- **Not compiled in the module clone.** Location: `src/Manager/BugSquad.cpp`, the guard sites and the wiring in
  `RandomPlayerbotMgr.cpp`. Only the pure roster policy has unit tests; the game-facing code builds only in the server build.
  Fix: build and read the first compile and the first start with `AiPlayerbot.BugSquad.Enable = 1`.
- **Cross-faction teams need core settings.** Location: roster (`BugSquadRosterPolicy::FactionOf`). Both factions on one
  continent means a mixed group and guild; the core refuses these unless `AllowTwoSide.Interaction.Group` and
  `AllowTwoSide.Interaction.Guild` are 1. Fix: set both on the realm, or give each faction its own five (decision for phase 2).
- **Add events outlive a disabled squad.** Location: `RandomPlayerbotMgr::AddBugSquadBot`. After `Enable` goes back to 0 the
  saved "add" rows keep the characters in the random machinery's bookkeeping without the squad rules. Fix: clear the rows of
  the squad's guids at start when disabled.
- **Squad bots may queue for battlegrounds.** Location: battleground join actions. Not guarded in phase 1.
- **Race pool.** Location: `BugSquadRosterPolicy::RacesOf`. Worgen, goblin and pandaren are not used. Fix: add them with the
  race and class checks of the core.
