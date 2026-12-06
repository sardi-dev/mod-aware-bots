#ifndef _PLAYERBOT_ACCEPTINVITATIONACTION_H
#define _PLAYERBOT_ACCEPTINVITATIONACTION_H

#include "Action.h"
#include "UseMeetingStoneAction.h"

class Player;
class PlayerbotAI;

// #177 (AC AcceptInvitationAction.h:15): base changed from Action to SummonAction so Execute() can
// call Teleport() for AC's summonWhenGroup behaviour (see the .cpp).
class AcceptInvitationAction : public SummonAction
{
public:
    AcceptInvitationAction(PlayerbotAI* botAI, const std::string name = "accept invitation");

    bool Execute(Event event) override;

    /// The goal check and the answer to the pending invite, on the thread that may change a group (GroupCalls.h).
    // inviterGuid: who sent the invite when known (0: the pending group's leader).
    bool AnswerInvite(uint64 inviterGuid = 0);

    // A player asked this bot to join ("join" command): the next invite is accepted without the goal check.
    static void NoteJoinRequest(Player* bot);
};

#endif
