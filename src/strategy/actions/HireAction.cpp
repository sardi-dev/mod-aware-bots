/*
 * Copyright (C) 2016+ AzerothCore <www.azerothcore.org>, released under GNU GPL v2 license, you may redistribute it
 * and/or modify it under version 2 of the License, or (at your option), any later version.
 */

/*
 * Ported from AC mod-playerbots Ai/Base/Actions/HireAction.cpp for #258. Differences:
 *  - RandomPlayerbotMgr::GetTradeDiscount() does not exist on this fork's manager (Manager/RandomPlayerbotMgr.h);
 *    AC's body (RandomPlayerbotMgr.cpp:3084-3095) is a GetEventValue() of "trade_discount_<masterGuid>", reproduced over the public GetValue(bot, name) (same helper as TradeStatusAction.cpp:97),
 *    here file-locally so the manager header stays untouched.
 *  - QueryResult/Field API of this core: PQuery + GetUInt64, not AC's fmt Query + Get<uint64>.
 */

#include "HireAction.h"

#include "ChatHelper.h"
#include "CharacterCache.h"
#include "DatabaseEnv.h"
#include "Event.h"
#include "PlayerbotOperation.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "PlayerbotAI.h"
#include "Playerbots.h"
#include "RandomPlayerbotMgr.h"
#include "WorldSession.h"

namespace
{
uint32 GetTradeDiscountLocal(Player* bot, Player* master)
{
    if (!master)
        return 0;

    std::ostringstream name;
    name << "trade_discount_" << master->GetGUIDLow();
    return sRandomPlayerbotMgr->GetValue(bot, name.str());
}

// The hire logs the bot out, which deletes this action's AI and the Player: on a map thread that happens inside the bot's own
// update. So the world thread does it, in this order: the logout (while the bot is online the account lookup answers with the
// session's account), the row, then the cached account, so the next question reads the new one.
class HireOperation : public PlayerbotOperation
{
public:
    HireOperation(BotGuid botGuid, uint32 account) : m_botGuid(botGuid), m_account(account) {}

    bool Execute() override
    {
        // By guid: the bot may be mid teleport (out of the world) or already logged out by the manager in this tick; its
        // rows and listing must go either way, or a later ProcessBot logs it in as a random bot on the new account.
        sRandomPlayerbotMgr->RemoveByGuid(m_botGuid);

        // Direct, so no reader can load the old account again between the cache entry going and the row changing.
        CharacterDatabase.DirectPExecute("UPDATE characters SET account = %u WHERE guid = %u", m_account, m_botGuid.GetCounter());
        sCharacterCache->ForgetCharacterAccount(m_botGuid);
        return true;
    }

    BotGuid GetBotGuid() const override { return m_botGuid; }
    uint32 GetPriority() const override { return 50; }
    std::string GetName() const override { return "Hire"; }

private:
    BotGuid m_botGuid;
    uint32 m_account;
};
}

bool HireAction::Execute(Event /*event*/)
{
    Player* master = GetMaster();
    if (!master)
        return false;

    if (!sRandomPlayerbotMgr->IsRandomBot(bot))
        return false;

    uint32 account = master->GetSession()->GetAccountId();
    QueryResult results = CharacterDatabase.PQuery("SELECT COUNT(*) FROM characters WHERE account = %u", account);

    uint32 charCount = 10;
    if (results)
    {
        Field* fields = results->Fetch();
        charCount = uint32(fields[0].GetUInt64());
    }

    if (charCount >= 10)
    {
        botAI->TellMaster("You already have the maximum number of characters");
        return false;
    }

    if (bot->getLevel() > master->getLevel())
    {
        botAI->TellMaster("You cannot hire higher level characters than you");
        return false;
    }

    uint32 discount = GetTradeDiscountLocal(bot, master);
    uint32 m = 1 + (bot->getLevel() / 10);
    uint32 moneyReq = m * 5000 * bot->getLevel();
    if (discount < moneyReq)
    {
        std::ostringstream out;
        out << "You cannot hire me - I barely know you. Make sure you have at least " << chat->formatMoney(moneyReq)
            << " as a trade discount";
        botAI->TellMaster(out.str());
        return false;
    }

    // Queued first: a full queue drops the hire, and then the bot says nothing and keeps its money. The operation runs on
    // the world thread after the maps finished, so this action may still use the bot below.
    if (!PlayerbotWorldThreadProcessor::instance().QueueOperation(std::make_unique<HireOperation>(bot->GetGUID(), account)))
        return false;

    botAI->TellMaster("I will join you at your next relogin");
    bot->SetMoney(moneyReq);

    return true;
}
