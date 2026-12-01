/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESTRIGGERS_H
#define PLAYERBOTS_TOESTRIGGERS_H

#include "Trigger.h"

// Terrace of Endless Spring, normal 10 and 25 players: one trigger per mechanic. The decision of each is a function of
// ToESPolicy.h; the facts it uses come from ToESShared.h. Sources: docs/raids/terrace-of-endless-spring.md.

// --- Protectors of the Endless ---

// A damage dealer is not on the protector of the kill order (Kaolan, Regail, Asani), and no Corrupted Waters stands.
class ToESProtectorOrderTrigger : public Trigger
{
public:
    ToESProtectorOrderTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes protector order") {}
    bool IsActive() override;
};

// Asani's Corrupted Waters lives and a damage dealer is not on it.
class ToESCorruptedWatersTrigger : public Trigger
{
public:
    ToESCorruptedWatersTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes corrupted waters") {}
    bool IsActive() override;
};

// A damage dealer stands too far from the Corrupted Waters to be reached by the Purified aura of its death.
class ToESWatersStandTrigger : public Trigger
{
public:
    ToESWatersStandTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes waters stand") {}
    bool IsActive() override;
};

// A protector carries Cleansing Waters and this bot has a spell that removes a magic buff from an enemy.
class ToESCleansingWatersTrigger : public Trigger
{
public:
    ToESCleansingWatersTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes cleansing waters") {}
    bool IsActive() override;
};

// A member is held by Lightning Prison, nobody needs a heal, and this healer can dispel it.
class ToESLightningPrisonTrigger : public Trigger
{
public:
    ToESLightningPrisonTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes lightning prison") {}
    bool IsActive() override;
};

// The bot stands on or beside a Defiled Ground.
class ToESDefiledGroundTrigger : public Trigger
{
public:
    ToESDefiledGroundTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes defiled ground") {}
    bool IsActive() override;
};

// --- Tsulong ---

// By night this member carries many Dread Shadows stacks and a Sunbeam has room.
class ToESSunbeamEnterTrigger : public Trigger
{
public:
    ToESSunbeamEnterTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes sunbeam enter") {}
    bool IsActive() override;
};

// By night this member stands in a Sunbeam with no stacks left.
class ToESSunbeamLeaveTrigger : public Trigger
{
public:
    ToESSunbeamLeaveTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes sunbeam leave") {}
    bool IsActive() override;
};

// An Unstable Sha is up and a damage dealer is not on it.
class ToESUnstableShaTrigger : public Trigger
{
public:
    ToESUnstableShaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes unstable sha") {}
    bool IsActive() override;
};

// By day no Unstable Sha is up and a damage dealer is not on a Fright Spawn or the Embodied Terror.
class ToESTerrorKillTrigger : public Trigger
{
public:
    ToESTerrorKillTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes terror kill") {}
    bool IsActive() override;
};

// By day the tank has the Embodied Terror to pick up or to walk in front of Tsulong.
class ToESTerrorTankTrigger : public Trigger
{
public:
    ToESTerrorTankTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes terror tank") {}
    bool IsActive() override;
};

// By day a healer stands out of the spot in front of Tsulong.
class ToESDayStandTrigger : public Trigger
{
public:
    ToESDayStandTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes day stand") {}
    bool IsActive() override;
};

// By day Tsulong is hurt, a healer can reach him, and no member is at critical health.
class ToESDayHealTrigger : public Trigger
{
public:
    ToESDayHealTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes day heal") {}
    bool IsActive() override;
};

// --- Lei Shi ---

// Lei Shi channels Get Away! and this member is not near her.
class ToESGetAwayTrigger : public Trigger
{
public:
    ToESGetAwayTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes get away") {}
    bool IsActive() override;
};

// Lei Shi is hidden, this member sees no clue of her spot and stands close to another member.
class ToESHideSpreadTrigger : public Trigger
{
public:
    ToESHideSpreadTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes hide spread") {}
    bool IsActive() override;
};

// Lei Shi is hidden and this member stands within sight of the clues of her spot.
class ToESHideAreaTrigger : public Trigger
{
public:
    ToESHideAreaTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes hide area") {}
    bool IsActive() override;
};

// Lei Shi is shielded and a damage dealer is not on the weakest active Animated Protector.
class ToESProtectDpsTrigger : public Trigger
{
public:
    ToESProtectDpsTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes protect dps") {}
    bool IsActive() override;
};

// Lei Shi is shielded and this tank has the Animated Protectors to pick up or Lei Shi to take back.
class ToESProtectTankTrigger : public Trigger
{
public:
    ToESProtectTankTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes protect tank") {}
    bool IsActive() override;
};

// --- Sha of Fear ---

// The Breath of Fear is near and this member is not behind the Wall of Light.
class ToESBreathWallTrigger : public Trigger
{
public:
    ToESBreathWallTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes breath wall") {}
    bool IsActive() override;
};

// Sha of Fear fights, no Champion of the Light stands, and this tank is not at the light.
class ToESLightKeeperTrigger : public Trigger
{
public:
    ToESLightKeeperTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes light keeper") {}
    bool IsActive() override;
};

// A shrine's crossbowman is alive and this member is not on it.
class ToESShrineBowmanTrigger : public Trigger
{
public:
    ToESShrineBowmanTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes shrine bowman") {}
    bool IsActive() override;
};

// The crossbowman is dead and the return point of the shrine glows.
class ToESShrineReturnTrigger : public Trigger
{
public:
    ToESShrineReturnTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes shrine return") {}
    bool IsActive() override;
};

// Sha of Fear carries Thrash and its target is this tank.
class ToESThrashTrigger : public Trigger
{
public:
    ToESThrashTrigger(PlayerbotAI* botAI) : Trigger(botAI, "toes thrash") {}
    bool IsActive() override;
};

#endif
