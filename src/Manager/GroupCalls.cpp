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
// Never destroyed: the world thread processor is a function-local singleton created earlier and destroyed later than this
// set would be, and its destructor clears the queue, which destroys operations that release their reservation here.
GroupCallPolicy::PendingSet& Pending()
{
    static GroupCallPolicy::PendingSet* const pending = new GroupCallPolicy::PendingSet;
    return *pending;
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
    if (facts.inWorld)
    {
        Map* map = bot->FindMap();
        facts.inInstance = map && (map->IsDungeon() || map->IsRaid()) && !bot->InBattleground();
    }
    return facts;
}

class GroupCallOperation : public PlayerbotOperation
{
public:
    GroupCallOperation(BotGuid botGuid, GroupCallPolicy::Kind kind, std::string name, uint64 expectedGroup,
        GroupCalls::Work work, uint32 otherLow, uint32 retries, bool reserved)
        : m_botGuid(botGuid), m_kind(kind), m_name(std::move(name)), m_expectedGroup(expectedGroup), m_work(std::move(work)),
          m_otherLow(otherLow), m_retries(retries), m_reserved(reserved)
    {
    }

    // Also covers an operation the queue drops unread (cleared, or never run): the bot may ask again.
    ~GroupCallOperation() override { ReleaseReservation(); }

    bool Execute() override
    {
        // The bot may be between maps: a far teleport takes it out of the world at once, and the plain lookup skips such a
        // player until it has arrived.
        Player* bot = ObjectAccessor::FindPlayerInOrOutOfWorld(m_botGuid);
        GroupCallPolicy::Drop const drop =
            GroupCallPolicy::Decide(GroupCallPolicy::RulesFor(m_kind), m_expectedGroup, ReadFacts(bot));

        if (GroupCallPolicy::ShouldRetry(drop, m_kind, m_retries))
        {
            // Back in the queue for the next run; the reservation goes with the new operation.
            m_reserved = false;
            PlayerbotWorldThreadProcessor::instance().QueueOperation(std::make_unique<GroupCallOperation>(
                m_botGuid, m_kind, m_name, m_expectedGroup, std::move(m_work), m_otherLow, m_retries + 1, true));
            return true;
        }

        // Released first: the work may ask for the same call again (a leave that fails and is retried).
        ReleaseReservation();

        if (drop != GroupCallPolicy::Drop::None)
        {
            SF_LOG_INFO("playerbots", "[GROUPQ] %s of %s dropped: %s%s", m_name.c_str(),
                bot ? bot->GetName().c_str() : std::to_string(m_botGuid.GetCounter()).c_str(), GroupCallPolicy::Describe(drop),
                m_retries ? " (after waiting for it to arrive)" : "");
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
        if (!m_reserved)
            return;

        m_reserved = false;
        Pending().Release(m_botGuid.GetCounter(), m_kind, m_otherLow);
    }

    BotGuid m_botGuid;
    GroupCallPolicy::Kind m_kind;
    std::string m_name;
    uint64 m_expectedGroup;
    GroupCalls::Work m_work;
    uint32 m_otherLow;
    uint32 m_retries;
    bool m_reserved;
};
}  // namespace

bool GroupCalls::MustQueue()
{
    return GroupCallPolicy::MustQueue(PlayerbotWorldThreadProcessor::OnWorldThread(),
        sWorld->getIntConfig(CONFIG_NUMTHREADS));
}

bool GroupCalls::IsPending(Player* bot, GroupCallPolicy::Kind kind, uint32 otherLow)
{
    return bot && Pending().Has(bot->GetGUIDLow(), kind, otherLow);
}

GroupCalls::Outcome GroupCalls::Submit(
    Player* bot, GroupCallPolicy::Kind kind, char const* name, uint64 expectedGroup, Work work, uint32 otherLow)
{
    if (!MustQueue())
    {
        work(bot);
        return Outcome::RanNow;
    }

    if (!Pending().Reserve(bot->GetGUIDLow(), kind, otherLow))
        return Outcome::Pending;

    // A full queue returns false and destroys the operation, which releases the reservation.
    if (!PlayerbotWorldThreadProcessor::instance().QueueOperation(std::make_unique<GroupCallOperation>(
            bot->GetGUID(), kind, name, expectedGroup, std::move(work), otherLow, 0, true)))
    {
        SF_LOG_ERROR("playerbots", "[GROUPQ] %s of %s lost: the world thread queue is full", name, bot->GetName().c_str());
        return Outcome::Lost;
    }

    return Outcome::Queued;
}
