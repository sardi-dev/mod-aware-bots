/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#ifndef AWARE_BOTS_GEAR_AUCTION_POLICY_H
#define AWARE_BOTS_GEAR_AUCTION_POLICY_H

#include "PricePolicy.h"

#include <cstdint>
#include <unordered_map>
#include <vector>

// Gear audit of 2026-12-06: the auction house held no gear at all. Every green and blue armor piece or weapon a random bot
// could not use went to the vendor on its next sale trip (BotSale: gear is "unwanted loot"), so the listing code, which
// takes what the vendor trip leaves, never saw one. A player holds a bind-on-equip piece he cannot wear for the auction
// house, and another class can use it. Under AiPlayerbot.Auction.GearHold.Enable a random bot that takes part in the auction
// house (BotAuction::Participates) keeps such a piece back from the vendor, within limits that make sure it never clogs
// the bags: bind-on-pickup pieces are soulbound and no auction can take them (the core's CanAuctionItem says so), junk
// and greys keep going to the vendor, a bot holds only a few pieces, never with its bags nearly full, and none for
// longer than MAX_HOLD_SECONDS. The price is the one of the price table (ADR 0033, 0034): the vendor price plus 10 percent
// is the floor of every range, and the piece is held only while a listing at the range minimum still beats the vendor
// after the deposit and the house's cut.
namespace GearAuctionPolicy
{
// Uncommon (green) and better; greys and whites are not worth a deposit.
constexpr uint32_t MIN_HOLD_QUALITY = 2;
constexpr uint32_t MAX_HELD_STACKS = 6;
constexpr uint32_t MAX_HOLD_SECONDS = 48 * 60 * 60;
// A bot with bags this full (percent used) sells everything it may, as before: the vendor trip's own trigger is 80.
constexpr uint32_t BAGS_HOLD_BELOW_PERCENT = 70;
// The faction houses charge 5 percent deposit and 5 percent cut (PricePolicy.h).
constexpr PricePolicy::HouseRates FACTION_HOUSE_RATES{ 5, 5 };

struct Facts
{
    bool enabled = false;          // AiPlayerbot.Auction.GearHold.Enable and the auction house itself
    bool participates = false;     // BotAuction::Participates
    bool gear = false;             // armor or weapon in a slot the audit counts
    bool tradable = false;         // the core's CanAuctionItem: not soulbound, not conjured, no expiry
    bool someClassCanUse = false;  // the item's class mask has a playable class
    bool hasRange = false;
    uint32_t quality = 0;
    uint32_t vendorSellPrice = 0;
    PricePolicy::PriceRange range;
    uint32_t heldBefore = 0;       // stacks already held in this pass
    uint32_t bagPercent = 0;       // percent of the bag slots in use
    uint32_t heldSeconds = 0;      // how long this piece has been held, 0 when new
};

enum class Verdict : uint8_t
{
    Hold,
    Off,
    NotParticipant,
    NotGear,
    NotTradable,
    LowQuality,
    NoRange,
    BelowVendor,
    TooMany,
    BagsFull,
    TooOld
};

inline Verdict Judge(Facts const& facts)
{
    if (!facts.enabled)
        return Verdict::Off;
    if (!facts.participates)
        return Verdict::NotParticipant;
    if (!facts.gear || !facts.someClassCanUse)
        return Verdict::NotGear;
    if (!facts.tradable)
        return Verdict::NotTradable;
    if (facts.quality < MIN_HOLD_QUALITY)
        return Verdict::LowQuality;
    if (!facts.hasRange || !PricePolicy::IsTradable(facts.range))
        return Verdict::NoRange;
    // The owner's floor (vendor price plus 10 percent) and the real test, a listing that beats the vendor after costs.
    if (uint64_t(facts.range.minCopper) * 100 < uint64_t(facts.vendorSellPrice) * 110 ||
        !PricePolicy::ListingBeatsVendor(facts.range, 1, facts.vendorSellPrice, FACTION_HOUSE_RATES, PricePolicy::LISTING_SECONDS))
        return Verdict::BelowVendor;
    if (facts.bagPercent >= BAGS_HOLD_BELOW_PERCENT)
        return Verdict::BagsFull;
    if (facts.heldBefore >= MAX_HELD_STACKS)
        return Verdict::TooMany;
    if (facts.heldSeconds >= MAX_HOLD_SECONDS)
        return Verdict::TooOld;
    return Verdict::Hold;
}

inline bool Hold(Facts const& facts)
{
    return Judge(facts) == Verdict::Hold;
}

inline char const* Name(Verdict verdict)
{
    switch (verdict)
    {
        case Verdict::Hold: return "hold";
        case Verdict::Off: return "off";
        case Verdict::NotParticipant: return "not a participant";
        case Verdict::NotGear: return "not gear";
        case Verdict::NotTradable: return "not tradable";
        case Verdict::LowQuality: return "low quality";
        case Verdict::NoRange: return "no price range";
        case Verdict::BelowVendor: return "does not beat the vendor";
        case Verdict::TooMany: return "too many held";
        case Verdict::BagsFull: return "bags nearly full";
        case Verdict::TooOld: return "held too long";
    }
    return "";
}

// When each held piece was first held back, per bot, in seconds of wall time. A restart empties it, which only gives a
// piece another MAX_HOLD_SECONDS. The caller locks.
class HoldBook
{
public:
    // Seconds this piece has been held, noting `now` as the start the first time it is seen. isNew is set on that first time.
    uint32_t Age(uint32_t bot, uint64_t item, uint32_t now, bool& isNew)
    {
        auto& items = _books[bot];
        auto const found = items.find(item);
        if (found == items.end())
        {
            items[item] = now ? now : 1;
            isNew = true;
            return 0;
        }
        isNew = false;
        return now > found->second ? now - found->second : 0;
    }

    // Forgets every piece of this bot that is not in `held`: sold, listed, equipped, or no longer held.
    void Keep(uint32_t bot, std::vector<uint64_t> const& held)
    {
        auto const books = _books.find(bot);
        if (books == _books.end())
            return;
        for (auto item = books->second.begin(); item != books->second.end();)
        {
            bool kept = false;
            for (uint64_t guid : held)
                kept = kept || guid == item->first;
            item = kept ? std::next(item) : books->second.erase(item);
        }
        if (books->second.empty())
            _books.erase(books);
    }

    // The pieces held for a bot (tests and the summary).
    size_t Held(uint32_t bot) const
    {
        auto const books = _books.find(bot);
        return books == _books.end() ? 0 : books->second.size();
    }

private:
    std::unordered_map<uint32_t, std::unordered_map<uint64_t, uint32_t>> _books;
};
}  // namespace GearAuctionPolicy

#endif
