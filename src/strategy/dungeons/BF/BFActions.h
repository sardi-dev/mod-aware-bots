#pragma once
#include "Action.h"
#include "AttackActions.h"
#include "MovementActions.h"

class BfNovaAction : public MovementAction
{
public:
    BfNovaAction(PlayerbotAI* botAI) : MovementAction(botAI, "bf nova") {}
    bool Execute(Event event) override;
};

class BfDominationAction : public Action
{
public:
    BfDominationAction(PlayerbotAI* botAI) : Action(botAI, "bf domination") {}
    bool Execute(Event event) override;
};
class BfSpreadAction : public MovementAction
{
public:
    BfSpreadAction(PlayerbotAI* botAI) : MovementAction(botAI, "bf spread") {}
    bool Execute(Event event) override;
};

class BfCloudAction : public MovementAction
{
public:
    BfCloudAction(PlayerbotAI* botAI) : MovementAction(botAI, "bf cloud") {}
    bool Execute(Event event) override;
};
