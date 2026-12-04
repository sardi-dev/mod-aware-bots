#ifndef AWARE_BOTS_INSTANCE_STRATEGY_POLICY_H
#define AWARE_BOTS_INSTANCE_STRATEGY_POLICY_H

// BT-906: when a bot's instance strategy (dungeon, raid) must be applied again. The strategy used to be applied only where
// PlayerbotAI::HandleTeleportAck finishes a far teleport. The core's dungeon finder finishes a bot's teleport itself
// (LFGMgr::Teleport calls WorldSession::FinalizeBotTeleport right after TeleportTo), so a bot that enters a dungeon by the
// finder never reached that code: on build 80 not one Temple of the Jade Serpent trigger ran (no [TJS] line in three full runs,
// and no "Added mop-tjs instance strategy" whisper to the leader). The bot's AI now compares the map its strategies were
// chosen for with the map it stands on.
#include <cstdint>

namespace InstanceStrategyPolicy
{
// Nothing applied yet (a bot AI is built before the first strategy choice).
constexpr std::uint32_t NO_MAP = 0xFFFFFFFFu;

constexpr bool Due(bool enabled, std::uint32_t appliedMapId, std::uint32_t currentMapId)
{
    return enabled && appliedMapId != currentMapId;
}
}  // namespace InstanceStrategyPolicy

#endif
