#ifndef AWARE_BOTS_TELEPORT_GATE_POLICY_H
#define AWARE_BOTS_TELEPORT_GATE_POLICY_H

// BT-881: which maps a far teleport meets the instance gates on. SkyFire's MapEntry::IsDungeon() is true for five player
// dungeons only (map_type 1); a raid is map_type 2 and a scenario 5. MapManager::CanPlayerEnter runs its gates (raid group,
// group-bound instance, instances per hour, access_requirement) for every map where MapEntry::IsInstance() is true, so the
// `.botscenario teleport` reason and the group difficulty step must not test IsDungeon() alone: on the Terrace of Endless
// Spring (map 996, a raid) every refusal read "unknown(not-an-instance-gate)" and the raid difficulty was never aligned.
#include <cstdint>

namespace TeleportGatePolicy
{
// Map.dbc map_type (DBCEnums.h MapTypes).
constexpr std::uint32_t MAP_TYPE_COMMON = 0;
constexpr std::uint32_t MAP_TYPE_DUNGEON = 1;
constexpr std::uint32_t MAP_TYPE_RAID = 2;
constexpr std::uint32_t MAP_TYPE_BATTLEGROUND = 3;
constexpr std::uint32_t MAP_TYPE_ARENA = 4;
constexpr std::uint32_t MAP_TYPE_SCENARIO = 5;

// MapEntry::IsInstance(): the maps MapManager::CanPlayerEnter checks beyond the instance template.
constexpr bool HasInstanceGates(std::uint32_t mapType)
{
    return mapType == MAP_TYPE_DUNGEON || mapType == MAP_TYPE_RAID || mapType == MAP_TYPE_SCENARIO;
}

// The maps whose entry reads the player's dungeon or raid difficulty (Player::GetDifficulty), which the group's must match.
constexpr bool TakesGroupDifficulty(std::uint32_t mapType) { return mapType == MAP_TYPE_DUNGEON || mapType == MAP_TYPE_RAID; }
}  // namespace TeleportGatePolicy

#endif
