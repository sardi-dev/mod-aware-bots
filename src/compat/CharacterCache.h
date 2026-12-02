/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * TrinityCore keeps an in-memory character cache (sCharacterCache); SkyFire answers the same questions through
 * ObjectMgr, World's character name data and the characters database. This class gives the module the TrinityCore
 * interface on top of those.
 */

#ifndef MOD_AWARE_BOTS_COMPAT_CHARACTERCACHE_H
#define MOD_AWARE_BOTS_COMPAT_CHARACTERCACHE_H

#include "BotGuid.h"
#include "BoundedCache.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "World.h"

#include <string>

class CharacterCache
{
public:
    static constexpr std::size_t ACCOUNT_CACHE_LIMIT = 8192;

    using AccountCacheType = BoundedCache<uint64, uint32, ACCOUNT_CACHE_LIMIT>;

    static AccountCacheType& AccountCache()
    {
        static AccountCacheType accounts;
        return accounts;
    }

    static CharacterCache* instance()
    {
        static CharacterCache cache;
        return &cache;
    }

    void AddCharacterCacheEntry(BotGuid const& guid, uint32 /*accountId*/, std::string const& name, uint8 gender, uint8 race, uint8 playerClass, uint8 level)
    {
        sWorld->AddCharacterNameData(guid.GetCounter(), name, gender, race, playerClass, level, realmID);
    }

    BotGuid GetCharacterGuidByName(std::string const& name) const { return BotGuid(sObjectMgr->GetPlayerGUIDByName(name)); }
    bool GetCharacterNameByGuid(BotGuid guid, std::string& name) const { return sObjectMgr->GetPlayerNameByGUID(guid, name); }
    // ObjectMgr answers an offline character with a synchronous query of the characters database, and bot AI asks from the
    // map threads (PlayerbotAI::IsInRealGuild asks for the guild leader's account in every activity check). The account of
    // a character changes only when the module moves it to another account (HireAction), which calls
    // ForgetCharacterAccount; the limit only bounds the memory.
    uint32 GetCharacterAccountIdByGuid(BotGuid guid) const
    {
        return AccountCache().GetOrLoad(uint64(guid), [guid] { return sObjectMgr->GetPlayerAccountIdByGUID(guid); });
    }

    void ForgetCharacterAccount(BotGuid guid) const { AccountCache().Erase(uint64(guid)); }

    uint32 GetCharacterAccountIdByName(std::string const& name) const
    {
        uint64 guid = sObjectMgr->GetPlayerGUIDByName(name);
        return guid ? sObjectMgr->GetPlayerAccountIdByGUID(guid) : 0;
    }

    uint8 GetCharacterLevelByGuid(BotGuid guid) const
    {
        CharacterNameData const* data = sWorld->GetCharacterNameData(guid.GetCounter());
        return data ? data->m_level : 0;
    }

    BotGuid::LowType GetCharacterGuildIdByGuid(BotGuid guid) const { return Player::GetGuildIdFromDB(guid); }
};

#define sCharacterCache CharacterCache::instance()

#endif
