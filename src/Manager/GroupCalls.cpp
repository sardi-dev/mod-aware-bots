/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "GroupCalls.h"

#include "BotGuid.h"
#include "Group.h"
#include "Log.h"
#include "Map.h"
#include "ObjectAccessor.h"
#include "Player.h"
#include "PlayerbotOperation.h"
#include "PlayerbotWorldThreadProcessor.h"
#include "World.h"

#include <memory>
#include <string>

namespace
{
GroupCallPolicy::PendingSet& Pending()
{
    static GroupCallPolicy::PendingSet pending;
    return pending;
}

GroupCallPolicy::Facts ReadFacts(Player* bot)
{
    GroupCallPolicy::Facts facts;
    if (!bot)
        return facts;

    facts.found = true;
    facts.inWorld = bot->IsInWorld();
    if (Group* group = bot->GetGroup())
    {
        facts.inGroup = true;
        facts.groupGuid = group->GetGUID();
    }
    facts.hasInvite = bot->GetGroupInvite() != nullptr;
    facts.inCombat = bot->IsInCombat();
    facts.inBattleground = bot->InBattleground();
    Map* map = bot->FindMap();
    facts.inInstance = map && (map->IsDungeon() || map->IsRaid()) && !bot->InBattleground();
    return facts;
}

class GroupCallOperation : public PlayerbotOperation
{
public:
    GroupCallOperation(BotGuid botGuid, GroupCallPolicy::Kind kind, std::string name, uint64 expectedGroup, GroupCalls::Work work)
        : m_botGuid(botGuid), m_kind(kind), m_name(std::move(name)), m_expectedGroup(expectedGroup), m_work(std::move(work))
    {
    }

    // Also covers an operation the queue drops unread (cleared, or never run): the bot may ask again.
    ~GroupCallOperation() override { ReleaseReservation(); }

    bool Execute() override
    {
        Player* bot = ObjectAccessor::FindPlayer(m_botGuid);
        GroupCallPolicy::Drop const drop =
            GroupCallPolicy::Decide(GroupCallPolicy::RulesFor(m_kind), m_expectedGroup, ReadFacts(bot));

        // Released first: the work may ask for the same call again (a leave that fails and is retried).
        ReleaseReservation();

        if (drop != GroupCallPolicy::Drop::None)
        {
            SF_LOG_INFO("playerbots", "[GROUPQ] %s of %s dropped: %s", m_name.c_str(),
                bot ? bot->GetName().c_str() : std::to_string(m_botGuid.GetCounter()).c_str(), GroupCallPolicy::Describe(drop));
            return false;
        }

        m_work(bot);
        return true;
    }

    BotGuid GetBotGuid() const override { return m_botGuid; }
    uint32 GetPriority() const override { return 50; }  // player-facing, as GroupSetLeaderOperation
    std::string GetName() const override { return "Group " + m_name; }

private:
    void ReleaseReservation()
    {
        if (m_released || !GroupCallPolicy::HeldBackWhilePending(m_kind))
            return;

        m_released = true;
        Pending().Release(m_botGuid.GetCounter(), m_kind);
    }

    bool m_released = false;
    BotGuid m_botGuid;
    GroupCallPolicy::Kind m_kind;
    std::string m_name;
    uint64 m_expectedGroup;
    GroupCalls::Work m_work;
};
}  // namespace

bool GroupCalls::MustQueue()
{
    return GroupCallPolicy::MustQueue(PlayerbotWorldThreadProcessor::OnWorldThread(),
        sWorld->getIntConfig(CONFIG_NUMTHREADS));
}

bool GroupCalls::IsPending(Player* bot, GroupCallPolicy::Kind kind)
{
    return bot && Pending().Has(bot->GetGUIDLow(), kind);
}

GroupCalls::Outcome GroupCalls::Submit(Player* bot, GroupCallPolicy::Kind kind, char const* name, uint64 expectedGroup, Work work)
{
    if (!MustQueue())
    {
        work(bot);
        return Outcome::RanNow;
    }

    bool const heldBack = GroupCallPolicy::HeldBackWhilePending(kind);
    if (heldBack && !Pending().Reserve(bot->GetGUIDLow(), kind))
        return Outcome::Pending;

    // A full queue returns false and destroys the operation, which releases the reservation.
    if (!PlayerbotWorldThreadProcessor::instance().QueueOperation(
            std::make_unique<GroupCallOperation>(bot->GetGUID(), kind, name, expectedGroup, std::move(work))))
    {
        SF_LOG_ERROR("playerbots", "[GROUPQ] %s of %s lost: the world thread queue is full", name, bot->GetName().c_str());
        return Outcome::Lost;
    }

    return Outcome::Queued;
}
