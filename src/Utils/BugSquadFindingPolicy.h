/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 * Bug Squad findings are observations for review, not verdicts on the cause. Free of game types.
 */

#ifndef _PLAYERBOT_BUGSQUADFINDINGPOLICY_H
#define _PLAYERBOT_BUGSQUADFINDINGPOLICY_H

#include <algorithm>
#include <cstdint>
#include <iomanip>
#include <locale>
#include <sstream>
#include <string>
#include <vector>

namespace BugSquadFindingPolicy
{
constexpr std::size_t TEXT_LIMIT = 200;
constexpr std::size_t RETRY_ERROR_LIMIT = 30;

struct Entity
{
    std::string type;
    std::uint32_t id = 0;
};

struct Finding
{
    bool failed = false;
    std::string kind;
    Entity entity;
    std::string reason;
    std::string evidence;
};

inline Finding Fail(char const* kind, Entity const& entity, char const* reason, std::string const& evidence)
{
    return {true, kind, entity, reason, evidence};
}

struct GiverCheck
{
    Entity entity;
    bool inRange = false;
    bool loaded = false;
    bool alive = false;
    bool samePhase = false;
    bool questGiver = false;
    std::string evidence;
};

inline Finding CheckGiver(GiverCheck const& c)
{
    if (!c.inRange) return {};
    if (!c.loaded) return Fail("quest_giver_missing", c.entity, "no giver found", c.evidence);
    if (!c.alive) return Fail("quest_giver_missing", c.entity, "giver dead", c.evidence);
    if (!c.samePhase) return Fail("quest_giver_missing", c.entity, "giver in another phase", c.evidence);
    if (!c.questGiver) return Fail("quest_giver_missing", c.entity, "giver has no questgiver flag", c.evidence);
    return {};
}

struct EnderCheck
{
    Entity entity;
    bool complete = false;
    bool atEnder = false;
    bool loaded = false;
    bool alive = false;
    bool samePhase = false;
    bool friendly = false;
    bool questGiver = false;
    bool canReward = false;
    bool interact = false;
    std::string evidence;
};

inline Finding CheckEnder(EnderCheck const& c)
{
    if (!c.complete || !c.atEnder) return {};
    if (!c.loaded) return Fail("quest_ender_unusable", c.entity, "no ender found by the search around the bot", c.evidence);
    if (!c.alive) return Fail("quest_ender_unusable", c.entity, "ender dead", c.evidence);
    if (!c.samePhase) return Fail("quest_ender_unusable", c.entity, "ender in another phase", c.evidence);
    if (!c.friendly) return Fail("quest_ender_unusable", c.entity, "ender hostile", c.evidence);
    if (!c.questGiver) return Fail("quest_ender_unusable", c.entity, "ender has no questgiver flag now", c.evidence);
    if (!c.canReward) return Fail("quest_ender_unusable", c.entity, "reward refused", c.evidence);
    if (!c.interact) return Fail("quest_ender_unusable", c.entity, "core interaction check fails", c.evidence);
    return {};
}

struct ObjectiveCheck
{
    Entity entity;
    std::uint32_t actions = 0;
    std::uint32_t threshold = 0;
    std::uint32_t progressBefore = 0;
    std::uint32_t progressAfter = 0;
    std::string evidence;
};

inline Finding CheckObjective(ObjectiveCheck const& c)
{
    if (!c.threshold || c.actions < c.threshold || c.progressBefore != c.progressAfter) return {};
    return Fail("objective_uncreditable", c.entity, "no objective progress", "actions=" + std::to_string(c.actions) + " " + c.evidence);
}

struct DropCheck
{
    Entity entity;
    bool questCondition = false;
    std::uint32_t kills = 0;
    std::uint32_t threshold = 0;
    std::uint32_t drops = 0;
    std::string evidence;
};

inline Finding CheckDrop(DropCheck const& c)
{
    if (!c.questCondition || !c.threshold || c.kills < c.threshold || c.drops) return {};
    return Fail("quest_item_no_drop", c.entity, "no quest item drop", "kills=" + std::to_string(c.kills) + " " + c.evidence);
}

enum class Service { Vendor, Trainer, Flightmaster, Gossip };
struct ServiceCheck
{
    Entity entity;
    Service service = Service::Vendor;
    bool opened = false;
    bool emptyOrDeadEnd = false;
    std::string evidence;
};

inline Finding CheckService(ServiceCheck const& c)
{
    if (!c.opened || !c.emptyOrDeadEnd) return {};
    switch (c.service)
    {
        case Service::Vendor: return Fail("vendor_empty", c.entity, "vendor list empty", c.evidence);
        case Service::Trainer: return Fail("trainer_empty", c.entity, "trainer list empty", c.evidence);
        case Service::Flightmaster: return Fail("flightmaster_no_nodes", c.entity, "flightmaster has no nodes", c.evidence);
        case Service::Gossip: return Fail("gossip_dead_end", c.entity, "gossip option leads nowhere", c.evidence);
    }
    return {};
}

enum class Method { Path, AlternatePath, MountOff, UnseenHop };
inline char const* MethodName(Method m)
{
    switch (m)
    {
        case Method::Path: return "path";
        case Method::AlternatePath: return "alternate_path";
        case Method::MountOff: return "mount_off";
        case Method::UnseenHop: return "unseen_hop";
    }
    return "unknown";
}
struct Attempt
{
    Method method = Method::Path;
    bool succeeded = false;
    std::string error;
};
struct RetryDecision
{
    bool giveUp = false;
    bool complete = false;
    Method next = Method::Path;
    std::string evidence;
};

inline RetryDecision NextRetry(std::vector<Attempt> const& history)
{
    RetryDecision result;
    bool used[4] = {};
    std::string errors[4];
    for (Attempt const& a : history)
    {
        if (a.succeeded) result.complete = true;
        std::size_t index = 0;
        switch (a.method)
        {
            case Method::Path: index = 0; break;
            case Method::AlternatePath: index = 1; break;
            case Method::MountOff: index = 2; break;
            case Method::UnseenHop: index = 3; break;
        }
        used[index] = true;
        errors[index] = a.error.substr(0, RETRY_ERROR_LIMIT);
    }
    Method const methods[] = {Method::Path, Method::AlternatePath, Method::MountOff, Method::UnseenHop};
    for (std::size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
        if (used[i])
        {
            if (!result.evidence.empty()) result.evidence += "; ";
            result.evidence += std::string(MethodName(methods[i])) + ":" + errors[i];
        }
    if (result.complete) return result;
    for (std::size_t i = 0; i < sizeof(methods) / sizeof(methods[0]); ++i)
        if (!used[i]) { result.next = methods[i]; return result; }
    result.giveUp = true;
    return result;
}

// Reserve each method once; a later call means the previous retry did not finish the quest.
inline RetryDecision ReserveRetry(std::vector<Attempt>& history, std::string const& error)
{
    if (history.empty()) history.push_back({Method::Path, false, error});
    RetryDecision const decision = NextRetry(history);
    if (!decision.giveUp && !decision.complete) history.push_back({decision.next, false, error});
    return decision;
}

struct ReachabilityCheck
{
    Entity entity;
    std::uint32_t threshold = 0;
    std::vector<Attempt> attempts;
    std::string evidence;
};

inline Finding CheckReachability(ReachabilityCheck const& c)
{
    bool used[4] = {};
    for (Attempt const& a : c.attempts)
    {
        if (a.succeeded) return {};
        switch (a.method)
        {
            case Method::Path: used[0] = true; break;
            case Method::AlternatePath: used[1] = true; break;
            case Method::MountOff: used[2] = true; break;
            case Method::UnseenHop: used[3] = true; break;
        }
    }
    std::uint32_t count = 0;
    for (bool seen : used) if (seen) ++count;
    if (!c.threshold || count < c.threshold) return {};
    return Fail("unreachable_spot", c.entity, "no path to target", NextRetry(c.attempts).evidence + " " + c.evidence);
}

struct ReportStamp
{
    std::string bot;
    std::string kind;
    Entity entity;
    std::uint64_t timeMs = 0;
};

inline bool ReportDue(std::vector<ReportStamp> const& stamps, std::string const& bot, Finding const& finding,
                      std::uint64_t nowMs, std::uint64_t cooldownMs)
{
    if (!finding.failed) return false;
    for (ReportStamp const& s : stamps)
        if (s.bot == bot && s.kind == finding.kind && s.entity.type == finding.entity.type && s.entity.id == finding.entity.id &&
            (nowMs < s.timeMs || nowMs - s.timeMs < cooldownMs)) return false;
    return true;
}

// Keep a bounded report book for one bot. A zero capacity disables recording.
inline bool RecordReport(std::vector<ReportStamp>& stamps, std::string const& bot, Finding const& finding,
                         std::uint64_t nowMs, std::uint64_t cooldownMs, std::size_t capacity)
{
    if (!capacity || !ReportDue(stamps, bot, finding, nowMs, cooldownMs)) return false;
    while (stamps.size() >= capacity) stamps.erase(stamps.begin());
    stamps.push_back({bot, finding.kind, finding.entity, nowMs});
    return true;
}

inline std::string Clean(std::string const& value, std::size_t limit, bool token = false)
{
    std::string result;
    for (std::size_t i = 0; i < value.size();)
    {
        unsigned char ch = static_cast<unsigned char>(value[i]);
        std::size_t width = 1;
        if ((ch & 0xe0) == 0xc0) width = 2;
        else if ((ch & 0xf0) == 0xe0) width = 3;
        else if ((ch & 0xf8) == 0xf0) width = 4;
        if (width > 1)
        {
            if (i + width > value.size()) break;
            bool valid = true;
            for (std::size_t j = 1; j < width; ++j)
                if ((static_cast<unsigned char>(value[i + j]) & 0xc0) != 0x80) valid = false;
            if (!valid) { ++i; continue; }
            if (result.size() + width > limit) break;
            result.append(value, i, width);
            i += width;
            continue;
        }
        ++i;
        if (ch < 32 || ch == 127 || ch >= 128) continue;
        if (token && (ch == ' ' || ch == '"' || ch == '=')) ch = '_';
        else if (ch == '"') ch = '\'';
        if (result.size() == limit) break;
        result += static_cast<char>(ch);
    }
    return result.empty() && token ? "unknown" : result;
}

struct LogContext
{
    std::uint32_t map = 0;
    double x = 0;
    double y = 0;
    double z = 0;
    std::string bot;
};

inline std::string FormatLine(LogContext const& c, Finding const& f)
{
    std::ostringstream out;
    out.imbue(std::locale::classic());
    out << "[BUGSQUAD] kind=" << Clean(f.kind, TEXT_LIMIT, true)
        << " entity=" << Clean(f.entity.type, TEXT_LIMIT, true) << ':' << f.entity.id
        << " map=" << c.map << " pos=(" << std::fixed << std::setprecision(1) << c.x << ',' << c.y << ',' << c.z
        << ") bot=" << Clean(c.bot, TEXT_LIMIT, true) << " evidence=\"" << Clean(f.evidence, TEXT_LIMIT)
        << "\" reason=\"" << Clean(f.reason, TEXT_LIMIT) << '"';
    return out.str();
}
}  // namespace BugSquadFindingPolicy

#endif
