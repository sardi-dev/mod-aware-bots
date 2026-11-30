#pragma once
#include "Action.h"
#include "AttackActions.h"
#include "MovementActions.h"

class SpSpreadAction : public MovementAction
{
public:
    SpSpreadAction(PlayerbotAI* botAI) : MovementAction(botAI, "sp spread") {}
    bool Execute(Event event) override;
};

class SpFrontalAction : public MovementAction
{
public:
    SpFrontalAction(PlayerbotAI* botAI) : MovementAction(botAI, "sp frontal") {}
    bool Execute(Event event) override;
};


class SpTotemAction : public AttackAction
{
public:
    SpTotemAction(PlayerbotAI* botAI) : AttackAction(botAI, "sp totem") {}
    bool Execute(Event event) override;
};
