#pragma once
#include "Action.h"
#include "AttackActions.h"
#include "MovementActions.h"

class MtShellAction : public Action
{
public:
    MtShellAction(PlayerbotAI* botAI) : Action(botAI, "mt shell") {}
    bool Execute(Event event) override;
};

class MtBeaconAction : public AttackAction
{
public:
    MtBeaconAction(PlayerbotAI* botAI) : AttackAction(botAI, "mt beacon") {}
    bool Execute(Event event) override;
};

class MtFrostAction : public MovementAction
{
public:
    MtFrostAction(PlayerbotAI* botAI) : MovementAction(botAI, "mt frost") {}
    bool Execute(Event event) override;
};
