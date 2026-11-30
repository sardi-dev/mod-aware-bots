/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 *
 * Ported from AC mod-playerbots Ai/Base/Trigger/LootTriggers.cpp:41-50 (issue #151). LootAvailableTrigger
 * (AC :12-39) is ported into GenericTriggers.cpp instead - see the class comment in GenericTriggers.h.
 */

#include "LootTriggers.h"

#include "LootObjectStack.h"
#include "Playerbots.h"

bool FarFromCurrentLootTrigger::IsActive()
{
    LootObject loot = AI_VALUE(LootObject, "loot target");
    if (!loot.IsLootPossible(bot))
        return false;

    if (AI_VALUE2(float, "distance", "loot target") < INTERACTION_DISTANCE - 2.0f)
        return false;

    // The target was picked within 15 yd of the bot; if the group has walked on since, the walk back is the stop-and-go
    // the owner named, and it leaves the bot 30 to 100 yd from the leader and the tank (LootLeashPolicy.h). Dropped
    // without a skip: the corpse is taken again when the bot stands within reach of it with the leader near.
    WorldObject* corpse = loot.GetWorldObject(bot);
    float botFromLeader = 0.0f;
    if (corpse && !LootObjectStack::LeashAllows(bot, corpse, &botFromLeader))
    {
        SF_LOG_INFO("playerbots", "[LOOT] %s drops the walk to loot entry=%u at %.1f yd: %.1f yd from the leader",
                    bot->GetName().c_str(), corpse->GetEntry(), bot->GetDistance(corpse), botFromLeader);
        context->GetValue<LootObject>("loot target")->Set(LootObject());
        return false;
    }

    return true;
}

bool CanLootTrigger::IsActive() { return AI_VALUE(bool, "can loot"); }
