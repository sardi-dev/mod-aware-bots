# Known issues and tech debt

## Bug Squad (2026-12-09)

- **Not compiled in the module clone.** Location: `src/Manager/BugSquad.cpp`, the guard sites and the wiring in
  `RandomPlayerbotMgr.cpp`. Only the pure roster policy has unit tests; the game-facing code builds only in the server build.
  Fix: build and read the first compile and the first start with `AiPlayerbot.BugSquad.Enable = 1`.
- **Changing a team's faction needs new characters.** Location: `BugSquad.cpp` (`LoadRosterLocked`). Characters are matched to
  roster slots by class and race; after `AiPlayerbot.BugSquad.Faction.*` is flipped the old characters no longer match and are
  left alone (logged), and `CreateCharacters` only fills accounts that are not full. Fix: delete the squad's characters by hand
  before flipping, or add a tool that re-makes a mismatched slot.
- **Worgen and goblin start areas.** Location: `RandomPlayerbotFactory::CreateBotCharacter`. The characters are made at level 1 in
  their phased start areas and moved on by the first placement; the phase left over from the start quest chain is not cleared.
  Fix: check the first live start, then clear the start-area phase aura on placement if bots stay phased.
- **Add events outlive a disabled squad.** Location: `RandomPlayerbotMgr::AddBugSquadBot`. After `Enable` goes back to 0 the
  saved "add" rows keep the characters in the random machinery's bookkeeping without the squad rules. Fix: clear the rows of
  the squad's guids at start when disabled.
