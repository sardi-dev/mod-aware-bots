/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef PLAYERBOTS_TOESACTIONS_H
#define PLAYERBOTS_TOESACTIONS_H

#include "Action.h"
#include "AttackActions.h"
#include "MovementActions.h"

// Terrace of Endless Spring, normal 10 and 25 players: one action per mechanic, in the file of its boss
// (ToESActions_Protectors.cpp, _Tsulong.cpp, _LeiShi.cpp, _Sha.cpp). The bots only walk, pick targets and cast like a
// player: no auras added or removed, no teleports, no triggered casts. Sources:
// docs/raids/terrace-of-endless-spring.md.

// --- Protectors of the Endless ---

// Attacks the protector of the kill order: Kaolan, then Regail, then Asani.
class ToESProtectorOrderAction : public AttackAction
{
public:
    ToESProtectorOrderAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes protector order") {}
    bool Execute(Event event) override;
};

// Attacks Asani's Corrupted Waters, which gives the protectors their haste while it lives.
class ToESCorruptedWatersAction : public AttackAction
{
public:
    ToESCorruptedWatersAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes corrupted waters") {}
    bool Execute(Event event) override;
};

// Steps within reach of the Corrupted Waters so its death's Purified aura lands on the bot.
class ToESWatersStandAction : public MovementAction
{
public:
    ToESWatersStandAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes waters stand") {}
    bool Execute(Event event) override;
};

// Removes the Cleansing Waters buff from a protector with the bot's offensive magic dispel.
class ToESCleansingWatersAction : public Action
{
public:
    ToESCleansingWatersAction(PlayerbotAI* botAI) : Action(botAI, "toes cleansing waters") {}
    bool Execute(Event event) override;
};

// Dispels a member's Lightning Prison once nobody needs a heal.
class ToESLightningPrisonAction : public Action
{
public:
    ToESLightningPrisonAction(PlayerbotAI* botAI) : Action(botAI, "toes lightning prison") {}
    bool Execute(Event event) override;
};

// Walks out of Defiled Ground.
class ToESDefiledGroundAction : public MovementAction
{
public:
    ToESDefiledGroundAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes defiled ground") {}
    bool Execute(Event event) override;
};

// --- Tsulong ---

// Runs into the Sunbeam to drop Dread Shadows stacks.
class ToESSunbeamEnterAction : public MovementAction
{
public:
    ToESSunbeamEnterAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes sunbeam enter") {}
    bool Execute(Event event) override;
};

// Leaves the Sunbeam once the stacks are gone, so another member can use it.
class ToESSunbeamLeaveAction : public MovementAction
{
public:
    ToESSunbeamLeaveAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes sunbeam leave") {}
    bool Execute(Event event) override;
};

// Attacks the Unstable Sha closest to Tsulong.
class ToESUnstableShaAction : public AttackAction
{
public:
    ToESUnstableShaAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes unstable sha") {}
    bool Execute(Event event) override;
};

// Attacks a Fright Spawn, else the Embodied Terror, while no Unstable Sha is up.
class ToESTerrorKillAction : public AttackAction
{
public:
    ToESTerrorKillAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes terror kill") {}
    bool Execute(Event event) override;
};

// The tank picks the Embodied Terror up and walks it twenty yards in front of Tsulong.
class ToESTerrorTankAction : public AttackAction
{
public:
    ToESTerrorTankAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes terror tank") {}
    bool Execute(Event event) override;
};

// A healer walks to the spot in front of Tsulong.
class ToESDayStandAction : public MovementAction
{
public:
    ToESDayStandAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes day stand") {}
    bool Execute(Event event) override;
};

// A healer heals Tsulong.
class ToESDayHealAction : public Action
{
public:
    ToESDayHealAction(PlayerbotAI* botAI) : Action(botAI, "toes day heal") {}
    bool Execute(Event event) override;
};

// --- Lei Shi ---

// Walks towards Lei Shi during Get Away!
class ToESGetAwayAction : public MovementAction
{
public:
    ToESGetAwayAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes get away") {}
    bool Execute(Event event) override;
};

// Spreads from the other members while Lei Shi is hidden.
class ToESHideSpreadAction : public MovementAction
{
public:
    ToESHideSpreadAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes hide spread") {}
    bool Execute(Event event) override;
};

// Casts an area attack on the spot where Lei Shi hides.
class ToESHideAreaAction : public MovementAction
{
public:
    ToESHideAreaAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes hide area") {}
    bool Execute(Event event) override;
};

// Attacks the weakest active Animated Protector, whose death ends the shield.
class ToESProtectDpsAction : public AttackAction
{
public:
    ToESProtectDpsAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes protect dps") {}
    bool Execute(Event event) override;
};

// Picks the Animated Protectors up, or takes Lei Shi back, as the shield's number says.
class ToESProtectTankAction : public AttackAction
{
public:
    ToESProtectTankAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes protect tank") {}
    bool Execute(Event event) override;
};

// --- Sha of Fear ---

// Steps behind the Wall of Light before the Breath of Fear.
class ToESBreathWallAction : public MovementAction
{
public:
    ToESBreathWallAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes breath wall") {}
    bool Execute(Event event) override;
};

// The tank walks to the Pure Light so a Champion of the Light, and with it the wall, exists.
class ToESLightKeeperAction : public MovementAction
{
public:
    ToESLightKeeperAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes light keeper") {}
    bool Execute(Event event) override;
};

// Attacks the crossbowman of the shrine the bot was sent to.
class ToESShrineBowmanAction : public AttackAction
{
public:
    ToESShrineBowmanAction(PlayerbotAI* botAI) : AttackAction(botAI, "toes shrine bowman") {}
    bool Execute(Event event) override;
};

// Walks to the shrine's return point and clicks it.
class ToESShrineReturnAction : public MovementAction
{
public:
    ToESShrineReturnAction(PlayerbotAI* botAI) : MovementAction(botAI, "toes shrine return") {}
    bool Execute(Event event) override;
};

// The tank takes a defensive against Thrash's extra attacks.
class ToESThrashAction : public Action
{
public:
    ToESThrashAction(PlayerbotAI* botAI) : Action(botAI, "toes thrash") {}
    bool Execute(Event event) override;
};

#endif
