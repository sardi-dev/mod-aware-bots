/*
 * This file is part of the mod-playerbots module for AzerothCore. See AUTHORS file for Copyright
 * information; released under GNU GPL v2 license, redistribute/modify under version 2 of the License,
 * or (at your option) any later version.
 */

#include "TravelNode.h"
#include "TravelCalcLink.h"

#ifdef __GLIBC__
#include <malloc.h>
#endif
#include "Creature.h"
#include "BudgetValues.h"
#include "AStarOpenSet.h"
#include "CrossMapTripPolicy.h"
#include "StartEnclosurePolicy.h"  // BT-960
#include "DBCStores.h"
#include "DBCStructure.h"
#include "GameObjectData.h"
#include "Map.h"
#include "MapManager.h"
#include "ObjectMgr.h"
#include "PathGenerator.h"
#include "Player.h"
#include "Playerbots.h"
#include "Random.h"
#include "SharedDefines.h"
#include "TravelMgr.h"
#include "TransportDockPolicy.h"
#include "TransportMgr.h"
#include "DatabaseEnv.h"
#include "Unit.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <regex>
#include <unordered_set>

// TravelNodePath(float distance = 0.1f, float extraCost = 0, TravelNodePathType pathType = TravelNodePathType::walk,
// uint32 pathObject = 0, bool calculated = false, std::vector<uint8> maxLevelCreature = { 0,0,0 }, float swimDistance =
// 0)
std::string const TravelNodePath::print()
{
    std::ostringstream out;
    out << std::fixed << std::setprecision(1);
    out << distance << "f,";
    out << extraCost << "f,";
    out << std::to_string(uint8(pathType)) << ",";
    out << pathObject << ",";
    out << (calculated ? "true" : "false") << ",";
    out << std::to_string(maxLevelCreature[0]) << "," << std::to_string(maxLevelCreature[1]) << ","
        << std::to_string(maxLevelCreature[2]) << ",";
    out << swimDistance << "f";

    return out.str().c_str();
}

namespace
{
    /// True when `entry` is friendly toward the given faction template id (1 = alliance-ish,
    /// 2 = horde-ish, the same two templates upstream probes).
    bool IsFriendlyToFaction(FactionTemplateEntry const* entry, uint32 otherTemplateId)
    {
        FactionTemplateEntry const* other = sFactionTemplateStore.LookupEntry(otherTemplateId);
        if (!entry || !other)
            return false;

        return entry->IsFriendlyTo(*other);
    }
}

// Gets the extra information needed to properly calculate the cost.
void TravelNodePath::calculateCost(bool distanceOnly)
{
    std::unordered_map<FactionTemplateEntry const*, bool> aReact, hReact;

    bool aFriend, hFriend;

    if (calculated)
        return;

    distance = 0.1f;
    maxLevelCreature = {0, 0, 0};
    swimDistance = 0;

    WorldPosition lastPoint = WorldPosition();
    for (auto& point : path)
    {
        if (!distanceOnly)
        {
            // Upstream calls WorldPosition::getCreaturesNear(), which scans every spawn in the
            // world per point. Use the travel spawn grid index instead (see SpawnGridIndex).
            for (CreatureData const* cData : sTravelMgr.GetCreaturesNear(point, 50.0f))  // Agro radius + 5
            {
                CreatureTemplate const* cInfo = sObjectMgr->GetCreatureTemplate(cData->id);
                if (cInfo)
                {
                    FactionTemplateEntry const* factionEntry = sFactionTemplateStore.LookupEntry(cInfo->faction_A);
                    if (!factionEntry)
                        continue;

                    // LoA Unit::GetFactionReactionTo only takes a Unit as the target, so compare the
                    // two faction templates directly (same result for the friendly/hostile split).
                    if (aReact.find(factionEntry) == aReact.end())
                        aReact.insert(std::make_pair(factionEntry, IsFriendlyToFaction(factionEntry, 1)));
                    aFriend = aReact.find(factionEntry)->second;

                    if (hReact.find(factionEntry) == hReact.end())
                        hReact.insert(std::make_pair(factionEntry, IsFriendlyToFaction(factionEntry, 2)));
                    hFriend = hReact.find(factionEntry)->second;

                    if (maxLevelCreature[0] < cInfo->maxlevel && !aFriend && !hFriend)
                        maxLevelCreature[0] = cInfo->maxlevel;
                    if (maxLevelCreature[1] < cInfo->maxlevel && aFriend && !hFriend)
                        maxLevelCreature[1] = cInfo->maxlevel;
                    if (maxLevelCreature[2] < cInfo->maxlevel && !aFriend && hFriend)
                        maxLevelCreature[2] = cInfo->maxlevel;
                }
            }
        }

        if (lastPoint && point.GetMapId() == lastPoint.GetMapId())
        {
            if (!distanceOnly && (point.isInWater() || lastPoint.isInWater()))
                swimDistance += point.distance(lastPoint);

            distance += point.distance(lastPoint);
        }

        lastPoint = point;
    }

    if (!distanceOnly)
        calculated = true;
}

// The cost to travel this path.
float TravelNodePath::getCost(Player* bot, uint32 cGold)
{
    float modifier = 1.0f;  // Global modifier
    float timeCost = 0.1f;
    float runDistance = distance - swimDistance;
    float speed = 8.0f;      // default run speed
    float swimSpeed = 4.0f;  // default swim speed.

    if (bot)
    {
        if (getPathType() == TravelNodePathType::flightPath && pathObject)
        {
            if (!bot->IsAlive())
                return -1;

            TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(pathObject);

            if (!taxiPath)
                return -1;

            if (!bot->isTaxiCheater() && taxiPath->price > cGold)
                return -1;

            if (!bot->isTaxiCheater() && !bot->m_taxi.IsTaximaskNodeKnown(taxiPath->to))
                return -1;

            TaxiNodesEntry const* startTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->from);
            TaxiNodesEntry const* endTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->to);
            if (!startTaxiNode || !endTaxiNode ||
                !startTaxiNode->MountCreatureID[bot->GetTeamId() == TEAM_ALLIANCE ? 1 : 0] ||
                !endTaxiNode->MountCreatureID[bot->GetTeamId() == TEAM_ALLIANCE ? 1 : 0])
                return -1;
        }

        speed = bot->GetSpeed(MOVE_RUN);
        swimSpeed = bot->GetSpeed(MOVE_SWIM);

        if (bot->HasSpell(1066))
            swimSpeed *= 1.5;

        uint32 level = bot->getLevel();
        bool isAlliance = bot->GetTeamId() == TEAM_ALLIANCE;

        int factionAnnoyance = 0;
        if (maxLevelCreature.size() > 0)
        {
            int mobAnnoyance = (maxLevelCreature[0] - level) - 10;  // Mobs 10 levels below do not bother us.

            if (isAlliance)
                factionAnnoyance = (maxLevelCreature[2] - level) - 10;  // Opposite faction below 30 do not bother us.
            else if (!isAlliance)
                factionAnnoyance = (maxLevelCreature[1] - level) - 10;

            if (mobAnnoyance > 0)
                modifier += 0.1 * mobAnnoyance;  // For each level the whole path takes 10% longer.
            if (factionAnnoyance > 0)
                modifier += 0.3 * factionAnnoyance;  // For each level the whole path takes 10% longer.
        }
    }
    else if (getPathType() == TravelNodePathType::flightPath)
        return -1;

    if (getPathType() != TravelNodePathType::walk)
    {
        // Portals and boat/zeppelin links are generated with extraCost 0, which made the cost 0 -
        // and the A* in getRoute() drops every link whose cost is <= 0, so no cross-map route could
        // ever be found (issue #62). A hop must cost something; keep a small positive floor.
        timeCost = std::max(extraCost * modifier, 0.1f);
    }
    else
        timeCost = (runDistance / speed + swimDistance / swimSpeed) * modifier;

    return timeCost;
}

uint32 TravelNodePath::getPrice()
{
    if (getPathType() != TravelNodePathType::flightPath)
        return 0;

    if (!pathObject)
        return 0;

    TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(pathObject);

    if (!taxiPath)
        return 0;

    return taxiPath->price;
}

// Creates or appends the path from one node to another. Returns if the path.
TravelNodePath* TravelNode::buildPath(TravelNode* endNode, Unit* bot, bool postProcess)
{
    if (getMapId() != endNode->getMapId())
        return nullptr;

    TravelNodePath* returnNodePath;

    if (!hasPathTo(endNode))  // Create path if it doesn't exists
        returnNodePath = setPathTo(endNode, TravelNodePath(), false);
    else
        returnNodePath = getPathTo(endNode);  // Get the exsisting path.

    if (returnNodePath->getComplete())  // Path is already complete. Return it.
        return returnNodePath;

    std::vector<WorldPosition> path = returnNodePath->getPath();

    if (path.empty())
        path = {*getPosition()};  // Start the path from the current Node.

    WorldPosition* endPos = endNode->getPosition();  // Build the path to the end Node.

    path = endPos->getPathFromPath(path, bot);  // Pathfind from the existing path to the end Node.

    bool canPath = endPos->isPathTo(path);  // Check if we reached our destination.

    if (!canPath && endNode->hasLinkTo(this))  // Unable to find a path? See if the reverse is possible.
    {
        TravelNodePath backNodePath = *endNode->getPathTo(this);

        if (backNodePath.getPathType() == TravelNodePathType::walk)
        {
            std::vector<WorldPosition> bPath = backNodePath.getPath();

            if (!backNodePath.getComplete())  // Build it if it's not already complete.
            {
                if (bPath.empty())
                    bPath = {*endNode->getPosition()};  // Start the path from the end Node.

                WorldPosition* thisPos = getPosition();  // Build the path to this Node.

                bPath = thisPos->getPathFromPath(bPath, bot);  // Pathfind from the existing path to the this Node.

                canPath = thisPos->isPathTo(bPath);  // Check if we reached our destination.
            }
            else
                canPath = true;

            if (canPath)
            {
                std::reverse(bPath.begin(), bPath.end());
                path = bPath;
            }
        }
    }

    // Transports are (probably?) not solid at this moment. We need to walk over them so we need extra code for this.
    // Some portals are 'too' solid so we can't properly walk in them. Again we need to bypass this.
    if (!isTransport() && !isPortal() && (endNode->isPortal() || endNode->isTransport()))
    {
        if (endNode->isTransport() && path.back().isInWater())  // Do not swim to boats.
            canPath = false;
        else if (!canPath && endPos->isPathTo(path, 20.0f))  // Cheat a little for transports and portals.
        {
            path.push_back(*endPos);
            canPath = true;

            if (!endNode->hasPathTo(this) || !endNode->getPathTo(this)->getComplete())
            {
                std::vector<WorldPosition> reversePath = path;
                std::reverse(reversePath.begin(), reversePath.end());

                TravelNodePath* backNodePath = endNode->setPathTo(this, TravelNodePath(), false);

                backNodePath->setComplete(canPath);

                endNode->setLinkTo(this, true);

                backNodePath->setPath(reversePath);

                backNodePath->calculateCost(!postProcess);
            }
        }
    }

    if (isTransport() && path.size() > 1)
    {
        WorldPosition secondPos =
            *std::next(path.begin());  // This is to prevent bots from jumping in the water from a transport. Need to
                                       // remove this when transports are properly handled.
        if (secondPos.getMap() && secondPos.isInWater())
            canPath = false;
    }

    returnNodePath->setComplete(canPath);

    if (canPath && !hasLinkTo(endNode))
        setLinkTo(endNode, true);

    returnNodePath->setPath(path);

    if (!returnNodePath->getCalculated())
    {
        returnNodePath->calculateCost(!postProcess);
    }

    if (canPath && endNode->hasPathTo(this) && !endNode->hasLinkTo(this))
    {
        TravelNodePath* backNodePath = endNode->getPathTo(this);

        std::vector<WorldPosition> reversePath = path;
        reverse(reversePath.begin(), reversePath.end());
        backNodePath->setPath(reversePath);
        endNode->setLinkTo(this, true);

        if (!backNodePath->getCalculated())
        {
            backNodePath->calculateCost(!postProcess);
        }
    }

    return returnNodePath;
}

// Generic routine to remove references to nodes.
void TravelNode::removeLinkTo(TravelNode* node, bool removePaths)
{
    if (node)  // Unlink this specific node
    {
        if (removePaths)
            paths.erase(node);

        links.erase(node);
        routes.erase(node);
    }
    else
    {
        // Remove all references to this node.
        for (auto& node : TravelNodeMap::instance().getNodes())
        {
            if (node->hasPathTo(this))
                node->removeLinkTo(this, removePaths);
        }
        links.clear();
        paths.clear();
        routes.clear();
    }
}

std::vector<TravelNode*> TravelNode::getNodeMap(bool importantOnly, std::vector<TravelNode*> ignoreNodes)
{
    std::vector<TravelNode*> openList;
    std::vector<TravelNode*> closeList;

    openList.push_back(this);

    uint32 i = 0;

    while (i < openList.size())
    {
        TravelNode* currentNode = openList[i];

        i++;

        if (!importantOnly || currentNode->isImportant())
            closeList.push_back(currentNode);

        for (auto& nextPath : *currentNode->getLinks())
        {
            TravelNode* nextNode = nextPath.first;
            if (std::find(openList.begin(), openList.end(), nextNode) == openList.end())
            {
                if (ignoreNodes.empty() ||
                    std::find(ignoreNodes.begin(), ignoreNodes.end(), nextNode) == ignoreNodes.end())
                    openList.push_back(nextNode);
            }
        }
    }

    return closeList;
}

bool TravelNode::isUselessLink(TravelNode* farNode)
{
    if (getPathTo(farNode)->getPathType() != TravelNodePathType::walk)
        return false;

    float farLength;
    if (hasLinkTo(farNode))
        farLength = getPathTo(farNode)->getDistance();
    else
        farLength = getDistance(farNode);

    for (auto& link : *getLinks())
    {
        TravelNode* nearNode = link.first;
        float nearLength = link.second->getDistance();

        if (farNode == nearNode)
            continue;

        if (farNode->hasLinkTo(this) && !nearNode->hasLinkTo(this))
            continue;

        if (nearNode->hasLinkTo(farNode))
        {
            // Is it quicker to go past second node to reach first node instead of going directly?
            if (nearLength + nearNode->linkDistanceTo(farNode) < farLength * 1.1)
                return true;
        }
        else
        {
            TravelNodeRoute route = TravelNodeMap::instance().getRoute(nearNode, farNode, nullptr);

            if (route.isEmpty())
                continue;

            if (route.hasNode(this))
                continue;

            // Is it quicker to go past second (and multiple) nodes to reach the first node instead of going directly?
            if (nearLength + route.getTotalDistance() < farLength * 1.1)
                return true;
        }
    }

    return false;
}

void TravelNode::cropUselessLink(TravelNode* farNode)
{
    if (isUselessLink(farNode))
        removeLinkTo(farNode);
}

bool TravelNode::cropUselessLinks()
{
    bool hasRemoved = false;

    for (auto& firstLink : *getPaths())
    {
        TravelNode* farNode = firstLink.first;
        if (this->hasLinkTo(farNode) && this->isUselessLink(farNode))
        {
            this->removeLinkTo(farNode);
            hasRemoved = true;

            if (sPlayerbotAIConfig->hasLog("crop.csv"))
            {
                std::ostringstream out;
                out << getName() << ",";
                out << farNode->getName() << ",";
                WorldPosition().printWKT({*getPosition(), *farNode->getPosition()}, out, 1);
                out << std::fixed;

                sPlayerbotAIConfig->log("crop.csv", out.str().c_str());
            }
        }

        if (farNode->hasLinkTo(this) && farNode->isUselessLink(this))
        {
            farNode->removeLinkTo(this);
            hasRemoved = true;

            if (sPlayerbotAIConfig->hasLog("crop.csv"))
            {
                std::ostringstream out;
                out << getName() << ",";
                out << farNode->getName() << ",";
                WorldPosition().printWKT({*getPosition(), *farNode->getPosition()}, out, 1);
                out << std::fixed;

                sPlayerbotAIConfig->log("crop.csv", out.str().c_str());
            }
        }
    }

    return hasRemoved;

    /*

    //std::vector<std::pair<TravelNode*, TravelNode*>> toRemove;
    for (auto& firstLink : getLinks())
    {

        TravelNode* firstNode = firstLink.first;
        float firstLength = firstLink.second.getDistance();
        for (auto& secondLink : getLinks())
        {
            TravelNode* secondNode = secondLink.first;
            float secondLength = secondLink.second.getDistance();

            if (firstNode == secondNode)
                continue;

            if (std::find(toRemove.begin(), toRemove.end(), [firstNode, secondNode](std::pair<TravelNode*, TravelNode*>
    pair) {return pair.first == firstNode || pair.first == secondNode;}) != toRemove.end()) continue;

            if (firstNode->hasLinkTo(secondNode))
            {
                //Is it quicker to go past first node to reach second node instead of going directly?
                if (firstLength + firstNode->linkLengthTo(secondNode) < secondLength * 1.1)
                {
                    if (secondNode->hasLinkTo(this) && !firstNode->hasLinkTo(this))
                        continue;

                    toRemove.push_back(make_pair(this, secondNode));
                }
            }
            else
            {
                TravelNodeRoute route = TravelNodeMap::instance().getRoute(firstNode, secondNode, false);

                if (route.isEmpty())
                    continue;

                if (route.hasNode(this))
                    continue;

                //Is it quicker to go past first (and multiple) nodes to reach the second node instead of going
    directly? if (firstLength + route.getLength() < secondLength * 1.1)
                {
                    if (secondNode->hasLinkTo(this) && !firstNode->hasLinkTo(this))
                        continue;

                    toRemove.push_back(make_pair(this, secondNode));
                }
            }
        }

        //Reverse cleanup. This is needed when we add a node in an existing map.
        if (firstNode->hasLinkTo(this))
        {
            firstLength = firstNode->getPathTo(this)->getDistance();

            for (auto& secondLink : firstNode->getLinks())
            {
                TravelNode* secondNode = secondLink.first;
                float secondLength = secondLink.second.getDistance();

                if (this == secondNode)
                    continue;

                if (std::find(toRemove.begin(), toRemove.end(), [firstNode, secondNode](std::pair<TravelNode*,
    TravelNode*> pair) {return pair.first == firstNode || pair.first == secondNode; }) != toRemove.end()) continue;

                if (firstNode->hasLinkTo(secondNode))
                {
                    //Is it quicker to go past first node to reach second node instead of going directly?
                    if (firstLength + firstNode->linkLengthTo(secondNode) < secondLength * 1.1)
                    {
                        if (secondNode->hasLinkTo(this) && !firstNode->hasLinkTo(this))
                            continue;

                        toRemove.push_back(make_pair(this, secondNode));
                    }
                }
                else
                {
                    TravelNodeRoute route = TravelNodeMap::instance().getRoute(firstNode, secondNode, false);

                    if (route.isEmpty())
                        continue;

                    if (route.hasNode(this))
                        continue;

                    //Is it quicker to go past first (and multiple) nodes to reach the second node instead of going
    directly? if (firstLength + route.getLength() < secondLength * 1.1)
                    {
                        if (secondNode->hasLinkTo(this) && !firstNode->hasLinkTo(this))
                            continue;

                        toRemove.push_back(make_pair(this, secondNode));
                    }
                }
            }
        }

    }

    for (auto& nodePair : toRemove)
        nodePair.first->unlinkNode(nodePair.second, false);
        */
}

bool TravelNode::isEqual(TravelNode* compareNode)
{
    if (!hasLinkTo(compareNode))
        return false;

    if (!compareNode->hasLinkTo(this))
        return false;

    for (auto& node : TravelNodeMap::instance().getNodes())
    {
        if (node == this || node == compareNode)
            continue;

        if (node->hasLinkTo(this) != node->hasLinkTo(compareNode))
            return false;

        if (hasLinkTo(node) != compareNode->hasLinkTo(node))
            return false;
    }

    return true;
}

void TravelNode::print([[maybe_unused]] bool printFailed)
{
    // WorldPosition* startPosition = getPosition(); //not used, line marked for removal.

    uint32 mapSize = getNodeMap(true).size();

    std::ostringstream out;
    std::string name = getName();
    name.erase(std::remove(name.begin(), name.end(), '\"'), name.end());
    out << name.c_str() << ",";
    out << std::fixed << std::setprecision(2);
    point.printWKT(out);
    out << getZ() << ",";
    out << getO() << ",";
    out << (isImportant() ? 1 : 0) << ",";
    out << mapSize;

    sPlayerbotAIConfig->log("travelNodes.csv", out.str().c_str());

    std::vector<WorldPosition> ppath;

    for (auto& endNode : TravelNodeMap::instance().getNodes())
    {
        if (endNode == this)
            continue;

        if (!hasPathTo(endNode))
            continue;

        TravelNodePath* path = getPathTo(endNode);

        if (!hasLinkTo(endNode) && urand(0, 20) && !printFailed)
            continue;

        ppath = path->getPath();

        if (ppath.size() < 2 && hasLinkTo(endNode))
        {
            ppath.push_back(point);
            ppath.push_back(*endNode->getPosition());
        }

        if (ppath.size() > 1)
        {
            std::ostringstream out;

            uint32 pathType = 1;
            if (!hasLinkTo(endNode))
                pathType = 0;
            else if (path->getPathType() == TravelNodePathType::transport)
                pathType = 2;
            else if (path->getPathType() == TravelNodePathType::portal && getMapId() == endNode->getMapId())
                pathType = 3;
            else if (path->getPathType() == TravelNodePathType::portal)
                pathType = 4;
            else if (path->getPathType() == TravelNodePathType::flightPath)
                pathType = 5;
            else if (!path->getComplete())
                pathType = 6;

            out << pathType << ",";
            out << std::fixed << std::setprecision(2);
            point.printWKT(ppath, out, 1);
            out << path->getPathObject() << ",";
            out << path->getDistance() << ",";
            out << path->getCost() << ",";
            out << (path->getComplete() ? 0 : 1) << ",";
            out << std::to_string(path->getMaxLevelCreature()[0]) << ",";
            out << std::to_string(path->getMaxLevelCreature()[1]) << ",";
            out << std::to_string(path->getMaxLevelCreature()[2]);

            sPlayerbotAIConfig->log("travelPaths.csv", out.str().c_str());
        }
    }
}

// Attempts to move ahead of the path.
bool TravelPath::makeShortCut(WorldPosition startPos, float maxDist)
{
    if (getPath().empty())
        return false;

    float maxDistSq = maxDist * maxDist;
    float minDist = -1;
    float totalDist = fullPath.begin()->point.sqDistance(startPos);
    std::vector<PathNodePoint> newPath;
    WorldPosition firstNode;

    for (auto& p : fullPath)  // cycle over the full path
    {
        // if (p.point.getMapId() != startPos.getMapId())
        //    continue;

        if (p.point.GetMapId() == startPos.GetMapId())
        {
            float curDist = p.point.sqDistance(startPos);

            if (&p != &fullPath.front())
                totalDist += p.point.sqDistance(std::prev(&p)->point);

            if (curDist <
                sPlayerbotAIConfig->tooCloseDistance *
                    sPlayerbotAIConfig->tooCloseDistance)  // We are on the path. This is a good starting point
            {
                minDist = curDist;
                totalDist = curDist;
                newPath.clear();
            }

            if (p.type != NODE_PREPATH)  // Only look at the part after the first node and in the same map.
            {
                if (!firstNode)
                    firstNode = p.point;

                if (minDist == -1 || curDist < minDist ||
                    (curDist < maxDistSq && curDist < totalDist / 2))  // Start building from the last closest point or
                                                                       // a point that is close but far on the path.
                {
                    minDist = curDist;
                    totalDist = curDist;
                    newPath.clear();
                }
            }
        }

        newPath.push_back(p);
    }

    if (newPath.empty() || minDist > maxDistSq || newPath.front().point.GetMapId() != startPos.GetMapId())
    {
        clear();
        return false;
    }

    WorldPosition beginPos = newPath.begin()->point;

    // The old path seems to be the best.
    if (beginPos.distance(firstNode) < sPlayerbotAIConfig->tooCloseDistance)
        return false;

    // We are (nearly) on the new path. Just follow the rest.
    if (beginPos.distance(startPos) < sPlayerbotAIConfig->tooCloseDistance)
    {
        fullPath = newPath;
        return true;
    }

    std::vector<WorldPosition> toPath = startPos.getPathTo(beginPos, nullptr);

    // We can not reach the new begin position. Follow the complete path.
    if (!beginPos.isPathTo(toPath))
        return false;

    // Move to the new path and continue.
    fullPath.clear();
    addPath(toPath);
    addPath(newPath);

    return true;
}

bool TravelPath::shouldMoveToNextPoint(WorldPosition startPos, std::vector<PathNodePoint>::iterator beg,
                                       std::vector<PathNodePoint>::iterator ed, std::vector<PathNodePoint>::iterator p,
                                       float& moveDist, float maxDist)
{
    if (p == ed)  // We are the end. Stop now.
        return false;

    auto nextP = std::next(p);

    // We are moving to a area trigger node and want to move to the next teleport node.
    if (p->type == NODE_PORTAL && nextP->type == NODE_PORTAL && p->entry == nextP->entry)
    {
        return false;  // Move to teleport and activate area trigger.
    }

    // We are using a hearthstone.
    if (p->type == NODE_TELEPORT && nextP->type == NODE_TELEPORT && p->entry == nextP->entry)
    {
        return false;  // Move to teleport and activate area trigger.
    }

    // We are almost at a transport node. Move to the node before this.
    if (nextP->type == NODE_TRANSPORT && nextP->entry && moveDist > INTERACTION_DISTANCE)
    {
        return false;
    }

    // We are moving to a transport node.
    if (p->type == NODE_TRANSPORT && p->entry)
    {
        if (nextP->type != NODE_TRANSPORT && p != beg &&
            std::prev(p)->type != NODE_TRANSPORT)  // We are not using the transport. Skip it.
            return true;

        return false;  // Teleport to exit of transport.
    }

    // We are moving to a flightpath and want to fly.
    if (p->type == NODE_FLIGHTPATH && nextP->type == NODE_FLIGHTPATH)
    {
        return false;
    }

    float nextMove = p->point.distance(nextP->point);

    if (p->point.GetMapId() != startPos.GetMapId() ||
        ((moveDist + nextMove > maxDist || startPos.distance(nextP->point) > maxDist) && moveDist > 0))
    {
        return false;
    }

    moveDist += nextMove;

    return true;
}

// Next position to move to
WorldPosition TravelPath::getNextPoint(WorldPosition startPos, float maxDist, TravelNodePathType& pathType,
                                       uint32& entry)
{
    if (getPath().empty())
        return WorldPosition();

    auto beg = fullPath.begin();
    auto ed = fullPath.end();

    float minDist = 0.0f;
    auto startP = beg;

    // Get the closest point on the path to start from.
    for (auto p = startP; p != ed; p++)
    {
        if (p->point.GetMapId() != startPos.GetMapId())
            continue;

        float curDist = p->point.distance(startPos);

        if (curDist <= minDist || p == beg)
        {
            minDist = curDist;
            startP = p;
        }
    }

    float moveDist = startP->point.distance(startPos);

    // Move as far as we are allowed
    for (auto p = startP; p != ed; p++)
    {
        if (shouldMoveToNextPoint(startPos, beg, ed, p, moveDist, maxDist))
            continue;

        startP = p;

        break;
    }

    // We are moving towards a teleport. Move to portal an activate area trigger
    if (startP->type == NODE_PORTAL)
    {
        pathType = TravelNodePathType::portal;
        entry = startP->entry;
        return startP->point;
    }

    // We are using a hearthstone
    if (startP->type == NODE_TELEPORT)
    {
        pathType = TravelNodePathType::teleportSpell;
        entry = startP->entry;
        return startP->point;
    }

    // We are moving towards a flight path. Move to flight master and activate flight path.
    if (startP->type == NODE_FLIGHTPATH && startPos.distance(startP->point) < INTERACTION_DISTANCE)
    {
        pathType = TravelNodePathType::flightPath;
        entry = startP->entry;
        return startP->point;
    }

    // We are moving towards a boat/zeppelin. Return the transport node itself, with its entry, so
    // the caller walks onto the transport and boards it (issue #62). Upstream returns the far side
    // with type portal here - a teleport - but its real boarding code (MovementActions.cpp, lines
    // around 477: transport->AddPassenger / RemovePassenger) is commented out, so this is the
    // behaviour both upstream and this fork actually want.
    if (startP->type == NODE_TRANSPORT)
    {
        pathType = TravelNodePathType::transport;
        entry = startP->entry;
        return startP->point;
    }

    // We have to move far for next point. Try to make a cropped path.
    if (moveDist < sPlayerbotAIConfig->targetPosRecalcDistance && std::next(startP) != ed)
    {
        // std::vector<WorldPosition> path = startPos.getPathTo(std::next(startP)->point, nullptr);
        // startP->point = startPos.lastInRange(path, -1, maxDist);
        return WorldPosition();
    }

    return startP->point;
}

std::ostringstream const TravelPath::print()
{
    std::ostringstream out;

    out << sPlayerbotAIConfig->GetTimestampStr();
    out << "+00,"
        << "1,";
    out << std::fixed;

    WorldPosition().printWKT(getPointPath(), out, 1);

    return out;
}

float TravelNodeRoute::getTotalDistance()
{
    float totalLength = 0;
    for (uint32 i = 0; i < nodes.size() - 2; i++)
    {
        totalLength += nodes[i]->linkDistanceTo(nodes[i + 1]);
    }

    return totalLength;
}

TravelPath TravelNodeRoute::buildPath(std::vector<WorldPosition> pathToStart, std::vector<WorldPosition> pathToEnd,
                                      [[maybe_unused]] Unit* bot)
{
    TravelPath travelPath;

    if (!pathToStart.empty())  // From start position to start of path.
        travelPath.addPath(pathToStart, NODE_PREPATH);

    TravelNode* prevNode = nullptr;
    for (auto& node : nodes)
    {
        if (prevNode)
        {
            TravelNodePath* nodePath = nullptr;
            if (prevNode->hasPathTo(node))  // Get the path to the next node if it exists.
                nodePath = prevNode->getPathTo(node);

            if (!nodePath || !nodePath->getComplete())  // Build the path to the next node if it doesn't exist.
            {
                if (!prevNode->isTransport())
                    nodePath = prevNode->buildPath(node, nullptr);
                else  // For transports we have no proper path since the node is in air/water. Instead we build a
                      // reverse path and follow that.
                {
                    node->buildPath(prevNode, nullptr);  // Reverse build to get proper path.
                    nodePath = prevNode->getPathTo(node);
                }
            }

            TravelNodePath returnNodePath;

            if (!nodePath || !nodePath->getComplete())  // It looks like we can't properly path to our node. Make a
                                                        // temporary reverse path and see if that works instead.
            {
                returnNodePath =
                    *node->buildPath(prevNode, nullptr);  // Build reverse path and save it to a temporary variable.
                std::vector<WorldPosition> path = returnNodePath.getPath();
                std::reverse(path.begin(), path.end());  // Reverse the path
                returnNodePath.setPath(path);
                nodePath = &returnNodePath;
            }

            if (!nodePath || !nodePath->getComplete())  // If we can not build a path just try to move to the node.
            {
                travelPath.addPoint(*prevNode->getPosition(), NODE_NODE);
                prevNode = node;
                continue;
            }

            if (nodePath->getPathType() == TravelNodePathType::portal)  // Teleport to next node.
            {
                travelPath.addPoint(*prevNode->getPosition(), NODE_PORTAL, nodePath->getPathObject());  // Entry point
                travelPath.addPoint(*node->getPosition(), NODE_PORTAL, nodePath->getPathObject());      // Exit point
            }
            else if (nodePath->getPathType() == TravelNodePathType::transport)  // Move onto transport
            {
                travelPath.addPoint(*prevNode->getPosition(), NODE_TRANSPORT,
                                    nodePath->getPathObject());  // Departure point
                travelPath.addPoint(*node->getPosition(), NODE_TRANSPORT, nodePath->getPathObject());  // Arrival point
            }
            else if (nodePath->getPathType() == TravelNodePathType::flightPath)  // Use the flightpath
            {
                travelPath.addPoint(*prevNode->getPosition(), NODE_FLIGHTPATH,
                                    nodePath->getPathObject());  // Departure point
                travelPath.addPoint(*node->getPosition(), NODE_FLIGHTPATH, nodePath->getPathObject());  // Arrival point
            }
            else if (nodePath->getPathType() == TravelNodePathType::teleportSpell)
            {
                travelPath.addPoint(*prevNode->getPosition(), NODE_TELEPORT, nodePath->getPathObject());
                travelPath.addPoint(*node->getPosition(), NODE_TELEPORT, nodePath->getPathObject());
            }
            else
            {
                std::vector<WorldPosition> path = nodePath->getPath();

                if (path.size() > 1 &&
                    node != nodes.back())  // Remove the last point since that will also be the start of the next path.
                    path.pop_back();

                if (path.size() > 1 && prevNode->isPortal() &&
                    nodePath->getPathType() != TravelNodePathType::portal)  // Do not move to the area trigger if we
                                                                            // don't plan to take the portal.
                    path.erase(path.begin());

                if (path.size() > 1 && prevNode->isTransport() &&
                    nodePath->getPathType() !=
                        TravelNodePathType::transport)  // Do not move to the transport if we aren't going to take it.
                    path.erase(path.begin());

                travelPath.addPath(path, NODE_PATH);
            }
        }
        prevNode = node;
    }

    if (!pathToEnd.empty())
        travelPath.addPath(pathToEnd, NODE_PATH);

    return travelPath;
}

std::ostringstream const TravelNodeRoute::print()
{
    std::ostringstream out;

    out << sPlayerbotAIConfig->GetTimestampStr();
    out << "+00"
        << ",0,"
        << "\"LINESTRING(";

    for (auto& node : nodes)
    {
        out << std::fixed << node->getPosition()->getDisplayX() << " " << node->getPosition()->getDisplayY() << ",";
    }

    out << ")\"";

    return out;
}

TravelNode* TravelNodeMap::addNode(WorldPosition pos, std::string const preferedName, bool isImportant,
                                   bool checkDuplicate, [[maybe_unused]] bool transport,
                                   [[maybe_unused]] uint32 transportId)
{
    TravelNode* newNode;

    if (checkDuplicate)
    {
        newNode = getNode(pos, nullptr, 5.0f);
        if (newNode)
            return newNode;
    }

    std::string finalName = preferedName;

    if (!isImportant)
    {
        std::regex last_num("[[:digit:]]+$");
        finalName = std::regex_replace(finalName, last_num, "");
        uint32 nameCount = 1;

        for (auto& node : getNodes())
        {
            if (node->getName().find(preferedName + std::to_string(nameCount)) != std::string::npos)
                nameCount++;
        }

        if (nameCount)
            finalName += std::to_string(nameCount);
    }

    newNode = new TravelNode(pos, finalName, isImportant);

    m_nodes.push_back(newNode);

    return newNode;
}

void TravelNodeMap::removeNode(TravelNode* node)
{
    for (auto it = m_nodeIds.begin(); it != m_nodeIds.end();)
        if (it->second == node)
            it = m_nodeIds.erase(it);
        else
            ++it;
    node->removeLinkTo(nullptr, true);

    for (auto& tnode : m_nodes)
    {
        if (tnode == node)
        {
            delete tnode;
            tnode = nullptr;
        }
    }

    m_nodes.erase(std::remove(m_nodes.begin(), m_nodes.end(), nullptr), m_nodes.end());
}

void TravelNodeMap::fullLinkNode(TravelNode* startNode, Unit* bot)
{
    WorldPosition* startPosition = startNode->getPosition();
    std::vector<TravelNode*> linkNodes = getNodes(*startPosition);

    for (auto& endNode : linkNodes)
    {
        if (endNode == startNode)
            continue;

        if (startNode->hasLinkTo(endNode))
            continue;

        startNode->buildPath(endNode, bot);
        endNode->buildPath(startNode, bot);
    }

    startNode->setLinked(true);
}

std::vector<TravelNode*> TravelNodeMap::getNodes(WorldPosition pos, float range)
{
    std::vector<TravelNode*> retVec;

    for (auto& node : m_nodes)
    {
        if (node->getMapId() == pos.GetMapId())
            if (range == -1 || node->getDistance(pos) <= range)
                retVec.push_back(node);
    }

    std::sort(retVec.begin(), retVec.end(),
              [pos](TravelNode* i, TravelNode* j)
              { return i->getPosition()->distance(pos) < j->getPosition()->distance(pos); });

    return retVec;
}

TravelNode* TravelNodeMap::getNode(WorldPosition pos, [[maybe_unused]] std::vector<WorldPosition>& ppath, Unit* bot,
                                   float range)
{
    //float x = pos.getX(); //not used, line marked for removal.
    //float y = pos.getY(); //not used, line marked for removal.
    //float z = pos.getZ(); //not used, line marked for removal.

    if (bot && !bot->GetMap())
        return nullptr;

    uint32 c = 0;

    std::vector<TravelNode*> nodes = TravelNodeMap::instance().getNodes(pos, range);
    for (auto& node : nodes)
    {
        if (!bot || pos.canPathTo(*node->getPosition(), bot))
            return node;

        c++;

        if (c > 5)  // Max 5 attempts
            break;
    }

    return nullptr;
}

TravelNodeRoute TravelNodeMap::getRoute(TravelNode* start, TravelNode* goal, Player* bot, bool roamTrip)
{
    float botSpeed = bot ? bot->GetSpeed(MOVE_RUN) : 7.0f;

    if (start == goal)
        return TravelNodeRoute();

    // #847 (MoP, beyond AC; RoamTransport's BuildRoute only - every other caller keeps AC's search): the exit below
    // returns the first walkable node popped on ANY other map, and RoamTransport's ValidateRoute rejects such a route
    // for a same-map destination ("end-map") and any route into a dungeon ("leg-instance"). W86 R4 (Orgrimmar ->
    // Nordrassil, map 1): the Tol Barad portal's arrival (node 4059, map 732, f 0.3 below the Hyjal portal's) was
    // popped first -> "noroute end-map"; #846 org-up: the Ragefire Chasm entrance (1457 -> 1712, map 389) ->
    // "noroute leg-instance"; the w86 boot log has 15 end-map and 27 leg-instance noroutes for same-map
    // destinations, 7 leg-instance for cross-map ones. For a roam trip: a goal on the start's map is searched on that
    // map alone (links to other maps are not expanded, the hearthstone seed is skipped - the trip never accepts a
    // hearth for a same-map destination), and a link into an instance map is expanded only when the goal is there.
    bool const keepMap = roamTrip && goal->getMapId() == start->getMapId();

    // Basic A* algoritm
    std::unordered_map<TravelNode*, TravelNodeStub> m_stubs;

    TravelNodeStub* startStub = &m_stubs.insert(std::make_pair(start, TravelNodeStub(start))).first->second;

    TravelNodeStub* currentNode = nullptr;
    TravelNodeStub* childNode = nullptr;
    float f = 0.f;
    float g = 0.f;
    float h = 0.f;

    AStarOpenSet<TravelNodeStub> open;
    std::vector<TravelNodeStub*> closed;

    if (bot)
    {
        // AC TravelNode.cpp:1186-1203: the budget is reserved through the "free money for" value,
        // or unlimited under the gold cheat.
        PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
        if (botAI)
        {
            // AC's BotCheatMask::gold branch (10000000) is omitted: no bot-cheat-mask system on this
            // fork (see BudgetValues.h header).
            AiObjectContext* context = botAI->GetAiObjectContext();
            startStub->currentGold = AI_VALUE2(uint32, "free money for", (uint32)NeedMoneyFor::travel);
        }
        else
            startStub->currentGold = bot->GetMoney();

        // #611 item 7 (AC TravelNode.cpp:1205-1236): seed A* with a hearthstone "portal node"
        // (spell 8690) from the bot's start node to its home bind, at a flat 10 minute cost.
        // AC does `new PortalNode` on every call (the "if (!portNode)" guard is missing, the block
        // always runs) and leaks the previous one; here the node is created once per bot, kept in
        // teleportNodes[guid][8690] (which owns it), and re-pointed with SetPortal on each call.
        if (botAI && !keepMap && !bot->HasSpellCooldown(8690) && bot->IsAlive())
        {
            AiObjectContext* context = botAI->GetAiObjectContext();

            WorldPosition const home = AI_VALUE(WorldPosition, "home bind");
            TravelNode* homeNode = nullptr;
            if (!roamTrip)
                homeNode = TravelNodeMap::instance().getNode(home, nullptr, 10.0f);
            // BT-440 (roam trips only, beyond AC): the trip casts the hearthstone like a player, so the seed is offered
            // only when the bot carries the stone and is bound on the goal's continent (CrossMapTripPolicy::
            // HearthLegUsable). The route ends at the first walkable node on the goal's map (the A* exit below), so the
            // home node only marks where the spell lands the bot: the nearest walkable node within kHearthNodeRange of
            // the bind, instead of AC's 10 yd, which missed every inn without a node at the door.
            // BT-960: no hearth leg while bound inside a closed start (it leads back into the pocket).
            else if (CrossMapTripPolicy::HearthLegUsable(true, bot->HasItemCount(CrossMapTripPolicy::HEARTHSTONE_ITEM, 1),
                                                         false, home.GetMapId(), start->getMapId(), goal->getMapId()) &&
                     !StartEnclosurePolicy::HearthLeadsInside(home.GetMapId(), home.GetPositionX(),
                                                              home.GetPositionY(), home.GetPositionZ()))
            {
                constexpr float kHearthNodeRange = 100.0f;
                for (TravelNode* n : TravelNodeMap::instance().getNodes(home, kHearthNodeRange))
                    if (n->isWalking())
                    {
                        homeNode = n;
                        break;
                    }
            }
            if (homeNode)
            {
                // BT-440: teleportNodes is one map for every bot, and route builds run on the bots' map threads under
                // the shared graph lock only, so the slot lookup (which may insert) is serialised here.
                std::lock_guard<std::mutex> slotLock(TravelNodeMap::instance().m_teleportNodesMtx);
                TravelNode*& portSlot = TravelNodeMap::instance().teleportNodes[bot->GetGUID()][8690];
                if (!portSlot)
                    portSlot = new PortalNode(start);

                PortalNode* portNode = static_cast<PortalNode*>(portSlot);
                portNode->SetPortal(start, homeNode, 8690);

                childNode = &m_stubs.insert(std::make_pair(portNode, TravelNodeStub(portNode))).first->second;

                childNode->m_g = 10 * MINUTE;
                childNode->m_h = childNode->dataNode->fDist(goal) / botSpeed;
                childNode->m_f = childNode->m_g + childNode->m_h;
                // childNode->parent = startStub;

                open.Push(childNode, childNode->m_f);
                childNode->open = true;
            }
        }
    }

    // NOTE (issue #62): upstream rejects the search here with "open.size() == 0 && !start->
    // hasRouteTo(goal)". `open` is always empty at this point (it is only seeded just below), so
    // that reduces to "reject unless the precomputed route cache already knows the pair" - and the
    // cache only holds same-map pairs, so every cross-map (boat/zeppelin/portal) route came back
    // EMPTY. Let A* actually run; it walks the real links and finds cross-map routes.

    open.Push(startStub, startStub->m_f);
    startStub->open = true;

    // BT-696: pop n node from open for which f is minimal (a binary heap; an entry is current while its node is open
    // with that key, see AStarOpenSet).
    auto const entryIsCurrent = [](TravelNodeStub* stub, float key) { return stub->open && !(stub->m_f < key) && !(key < stub->m_f); };
    while ((currentNode = open.PopMin(entryIsCurrent)) != nullptr)
    {
        currentNode->open = false;

        currentNode->close = true;
        closed.push_back(currentNode);

        // BT-444 (roam trips only, beyond AC): AC stops at the first walkable node on ANY map other than the start's.
        // A roam trip then had to re-plan from there (hops), and the Deeprun Tram (map 369) leads only back to the
        // Eastern Kingdoms: 4 of 16 cross-continent trip starts on 2026-11-18 ended in the tram, and their re-plan was
        // refused "hop-back" (Elario: Stormwind, tram, Stormwind, given up). A roam trip to another map searches on to a
        // walkable node on the goal's own map, through any intermediate map (the instance filter below still applies).
        TravelNode* const cur = currentNode->dataNode;
        if (cur == goal ||
            (CrossMapTripPolicy::SearchMayEndOn(cur->getMapId(), start->getMapId(), goal->getMapId(), roamTrip) &&
             cur->isWalking()))
        {
            TravelNodeStub* parent = currentNode->parent;

            std::vector<TravelNode*> path;
            path.push_back(currentNode->dataNode);

            while (parent != nullptr)
            {
                path.push_back(parent->dataNode);
                parent = parent->parent;
            }

            reverse(path.begin(), path.end());

            return TravelNodeRoute(path);
        }

        for (auto const& link : *currentNode->dataNode->getLinks())  // for each successor n' of n
        {
            TravelNode* linkNode = link.first;
            if (roamTrip && linkNode->getMapId() != start->getMapId())  // #847: see keepMap above
            {
                if (keepMap)
                    continue;
                if (linkNode->getMapId() != goal->getMapId())
                    if (MapEntry const* linkMap = sMapStore.LookupEntry(linkNode->getMapId()))
                        if (linkMap->Instanceable())
                            continue;
            }
            float linkCost = link.second->getCost(bot, currentNode->currentGold);

            if (linkCost <= 0)
                continue;

            childNode = &m_stubs.insert(std::make_pair(linkNode, TravelNodeStub(linkNode))).first->second;
            g = currentNode->m_g + linkCost;  // stance from start + distance between the two nodes
            if ((childNode->open || childNode->close) &&
                childNode->m_g <= g)  // n' is already in opend or closed with a lower cost g(n')
                continue;             // consider next successor

            h = childNode->dataNode->fDist(goal) / botSpeed;
            f = g + h;  // compute f(n')
            childNode->m_f = f;
            childNode->m_g = g;
            childNode->m_h = h;
            childNode->parent = currentNode;

            if (bot && !bot->isTaxiCheater())
                childNode->currentGold = currentNode->currentGold - link.second->getPrice();

            if (childNode->close)
                childNode->close = false;

            // A node that is open already got a lower key above: it is pushed again, the old entry goes stale.
            open.Push(childNode, childNode->m_f);
            childNode->open = true;
        }
    }

    SF_LOG_DEBUG("playerbots",
                 "[ROUTE] A* exhausted: start map=%u (%zu links) goal map=%u (%zu links) open=%zu closed=%zu",
                 start->getMapId(), start->getLinks()->size(), goal->getMapId(), goal->getLinks()->size(),
                 open.Entries(), closed.size());
    return TravelNodeRoute();
}

TravelNodeRoute TravelNodeMap::getRoute(WorldPosition startPos, WorldPosition endPos,
                                        std::vector<WorldPosition>& startPath, Player* bot)
{
    if (m_nodes.empty())
        return TravelNodeRoute();

    std::vector<WorldPosition> newStartPath;
    std::vector<TravelNode*> startNodes = m_nodes, endNodes = m_nodes;

    if (!startNodes.size() || !endNodes.size())
         return TravelNodeRoute();

    // Partial sort to get the closest 5 nodes at the begin of the array. BT-401: a graph of fewer than 5 nodes (a pruned
    // or partly generated one) put the middle iterator past the end, which is undefined behaviour.
    size_t const closest = std::min<size_t>(5, startNodes.size());
    std::partial_sort(startNodes.begin(), startNodes.begin() + closest, startNodes.end(),
                      [startPos](TravelNode* i, TravelNode* j) { return i->fDist(startPos) < j->fDist(startPos); });

    std::partial_sort(endNodes.begin(), endNodes.begin() + closest, endNodes.end(),
                      [endPos](TravelNode* i, TravelNode* j) { return i->fDist(endPos) < j->fDist(endPos); });

    {
        std::string dbg;
        for (uint32 i = 0; i < 5 && i < startNodes.size(); ++i)
            dbg += " [" + std::to_string(uint32(startNodes[i]->getLinks()->size())) + " links map " +
                   std::to_string(startNodes[i]->getMapId()) + " fDist " +
                   std::to_string(uint32(startNodes[i]->fDist(startPos))) + "]";
        SF_LOG_DEBUG("playerbots", "[ROUTE] closest start nodes (links/map/fDist):%s", dbg.c_str());
    }

    // Cycle over the combinations of these 5 nodes (fewer in a smaller graph, BT-401).
    uint32 startI = 0, endI = 0;
    while (startI < closest && endI < closest)
    {
        TravelNode* startNode = startNodes[startI];
        TravelNode* endNode = endNodes[endI];

        WorldPosition startNodePosition = *startNode->getPosition();

        float maxStartDistance = startNode->isTransport() ? 20.0f : sPlayerbotAIConfig->targetPosRecalcDistance;

        TravelNodeRoute route = getRoute(startNode, endNode, bot);

        if (!route.isEmpty())
        {
            // Prefer the cropped path, else the direct path to the start node.
            newStartPath = startPath;
            bool const crop = startNodePosition.cropPathTo(newStartPath, maxStartDistance);
            if (!crop)
                newStartPath = startPos.getPathTo(startNodePosition, nullptr);

            SF_LOG_DEBUG("playerbots",
                         "[ROUTE] A* found a %u-node route via start node map %u (cropToStart=%d startDist=%u "
                         "approachPoints=%u)",
                         uint32(route.getNodes().size()), startNode->getMapId(), crop ? 1 : 0,
                         uint32(startPos.distance(startNodePosition)), uint32(newStartPath.size()));

            // issue #86: do NOT gate this on the old isPathTo check. It required the approach path to
            // end within targetPosRecalcDistance (0.1 yd) of the start node, which rejected almost
            // every route the A* found, so the graph was never used. MoveFarTo walks to the route's
            // first point and recovers from a bad approach itself (stuck detection + teleport).
            startPath = newStartPath;
            return route;
        }

        // Prefer a differnt end-node.
        endI++;

        // Cycle to a different start-node if needed.
        if (endI > startI + 1)
        {
            startI++;
            endI = 0;
        }
    }

    if (bot && !bot->HasSpellCooldown(8690))
    {
        startPath.clear();
        TravelNode* botNode = nullptr;
        {
            std::lock_guard<std::mutex> slotLock(TravelNodeMap::instance().m_teleportNodesMtx);  // BT-440
            botNode = new TravelNode(startPos, "Bot Pos", false);
            TravelNodeMap::instance().teleportNodes[bot->GetGUID()][0] = botNode;
        }

        botNode->setPoint(startPos);

        endI = 0;
        while (endI < 5)
        {
            TravelNode* endNode = endNodes[endI];
            TravelNodeRoute route = getRoute(botNode, endNode, bot);

            if (!route.isEmpty())
                return route;
            endI++;
        }
    }

    return TravelNodeRoute();
}

TravelPath TravelNodeMap::getFullPathLocked(WorldPosition startPos, WorldPosition endPos, Player* bot)
{
    // NOTE (issue #62): getFullPath takes the (shared) lock itself. Taking the exclusive lock here
    // as well deadlocked the world thread the first time a bot asked for a long-distance route: a
    // thread cannot hold both an exclusive and a shared lock on the same std::shared_timed_mutex.
    return getFullPath(startPos, endPos, bot);
}

TravelPath TravelNodeMap::getFullPath(WorldPosition startPos, WorldPosition endPos, Player* bot)
{
    TravelPath movePath;
    PlayerbotAI* botAI = GET_PLAYERBOT_AI(bot);
    std::vector<WorldPosition> beginPath, endPath;

    beginPath = endPos.getPathFromPath({startPos}, nullptr, 40);

    if (endPos.isPathTo(beginPath))
        return TravelPath(beginPath);

    //[[Node pathfinding system]]
    // We try to find nodes near the bot and near the end position that have a route between them.
    // Then bot has to move towards/along the route.
    // RAII: the old manual lock_shared/unlock_shared leaked the lock on the "route is empty" early
    // return below, which then deadlocked every later caller (issue #62).
    std::shared_lock<std::shared_timed_mutex> guard(TravelNodeMap::instance().m_nMapMtx);

    // Find the route of nodes starting at a node closest to the start position and ending at a node closest to the
    // endposition. Also returns longPath: The path from the start position to the first node in the route.
    TravelNodeRoute route = TravelNodeMap::instance().getRoute(startPos, endPos, beginPath, bot);

    if (route.isEmpty())
        return movePath;

    if (sPlayerbotAIConfig->hasLog("bot_pathfinding.csv"))
    {
        if (botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
        {
            sPlayerbotAIConfig->openLog("bot_pathfinding.csv", "w");
            sPlayerbotAIConfig->log("bot_pathfinding.csv", route.print().str().c_str());
        }
    }

    endPath = route.getNodes().back()->getPosition()->getPathTo(endPos, nullptr);
    movePath = route.buildPath(beginPath, endPath);

    if (sPlayerbotAIConfig->hasLog("bot_pathfinding.csv"))
    {
        if (botAI->HasStrategy("debug move", BOT_STATE_NON_COMBAT))
        {
            sPlayerbotAIConfig->openLog("bot_pathfinding.csv", "w");
            sPlayerbotAIConfig->log("bot_pathfinding.csv", movePath.print().str().c_str());
        }
    }

    return movePath;
}

bool TravelNodeMap::cropUselessNode(TravelNode* startNode)
{
    if (!startNode->isLinked() || startNode->isImportant())
        return false;

    std::vector<TravelNode*> ignore = {startNode};

    for (auto& node : getNodes(*startNode->getPosition(), 5000.f))
    {
        if (startNode == node)
            continue;

        if (node->getNodeMap(true).size() > node->getNodeMap(true, ignore).size())
            return false;
    }

    removeNode(startNode);

    return true;
}

TravelNode* TravelNodeMap::addZoneLinkNode(TravelNode* startNode)
{
    for (auto& path : *startNode->getPaths())
    {
        //TravelNode* endNode = path.first; //not used, line marked for removal.

        std::string zoneName = startNode->getPosition()->getAreaName(true, true);
        for (auto& pos : path.second.getPath())
        {
            std::string const newZoneName = pos.getAreaName(true, true);
            if (zoneName != newZoneName)
            {
                if (!getNode(pos, nullptr, 100.0f))
                {
                    std::string const nodeName = zoneName + " to " + newZoneName;
                    return TravelNodeMap::instance().addNode(pos, nodeName, false, true);
                }

                zoneName = newZoneName;
            }
        }
    }

    return nullptr;
}

TravelNode* TravelNodeMap::addRandomExtNode(TravelNode* startNode)
{
    std::unordered_map<TravelNode*, TravelNodePath> paths = *startNode->getPaths();

    if (paths.empty())
        return nullptr;

    for (uint32 i = 0; i < 20; i++)
    {
        auto random_it = std::next(std::begin(paths), urand(0, paths.size() - 1));

        TravelNode* endNode = random_it->first;
        std::vector<WorldPosition> path = random_it->second.getPath();

        if (path.empty())
            continue;

        // Prefer to skip complete links
        if (endNode->hasLinkTo(startNode) && startNode->hasLinkTo(endNode) && !urand(0, 20))
            continue;

        // Prefer to skip no links
        if (!startNode->hasLinkTo(endNode) && !urand(0, 20))
            continue;

        WorldPosition point = path[urand(0, path.size() - 1)];

        if (!getNode(point, nullptr, 100.0f))
            return TravelNodeMap::instance().addNode(point, startNode->getName(), false, true);
    }

    return nullptr;
}

void TravelNodeMap::manageNodes(Unit* bot, bool mapFull)
{
    bool rePrint = false;

    if (!bot->GetMap())
        return;

    if (m_nMapMtx.try_lock())
    {
        TravelNode* startNode;
        TravelNode* newNode;

        for (auto startNode : m_nodes)
        {
            cropUselessNode(startNode);
        }

        // Pick random Node
        for (uint32 i = 0; i < (mapFull ? (uint32)20 : (uint32)1); i++)
        {
            std::vector<TravelNode*> rnodes = getNodes(WorldPosition(bot));

            if (!rnodes.empty())
            {
                uint32 j = urand(0, rnodes.size() - 1);

                startNode = rnodes[j];
                newNode = nullptr;

                bool nodeDone = false;

                if (!nodeDone)
                    nodeDone = cropUselessNode(startNode);

                if (!nodeDone && !urand(0, 20))
                    newNode = addZoneLinkNode(startNode);

                if (!nodeDone && !newNode && !urand(0, 20))
                    newNode = addRandomExtNode(startNode);

                rePrint = nodeDone || rePrint || newNode;
            }
        }

        if (rePrint && (mapFull || !urand(0, 20)))
            printMap();

        m_nMapMtx.unlock();
    }

    TravelNodeMap::instance().m_nMapMtx.lock_shared();

    if (!rePrint && mapFull)
        printMap();

    m_nMapMtx.unlock_shared();
}

void TravelNodeMap::generateNpcNodes()
{
    // Upstream walks WorldPosition::getCreaturesNear(); the LoA WorldPosition port does not carry
    // that helper, so read the spawn store directly (one pass over every creature spawn).
    std::unordered_map<uint32, std::pair<CreatureTemplate const*, WorldPosition>> bossMap;

    for (auto const& itr : sObjectMgr->GetAllCreatureData())
    {
        CreatureData const& creatureData = itr.second;

        WorldPosition guidP(creatureData.mapid, creatureData.posX, creatureData.posY, creatureData.posZ,
                            creatureData.orientation);

        CreatureTemplate const* cInfo = sObjectMgr->GetCreatureTemplate(creatureData.id);
        if (!cInfo)
            continue;

        uint32 const flagMask = UNIT_NPC_FLAG_INNKEEPER | UNIT_NPC_FLAG_FLIGHTMASTER | UNIT_NPC_FLAG_SPIRITHEALER |
                                UNIT_NPC_FLAG_SPIRITGUIDE;

        // The spawn row may override the template npc flags; honour both.
        uint32 npcFlags = cInfo->npcflag | creatureData.npcflag;

        if (npcFlags & flagMask)
        {
            std::string nodeName = guidP.getAreaName(false);

            if (npcFlags & UNIT_NPC_FLAG_INNKEEPER)
                nodeName += " innkeeper";
            else if (npcFlags & UNIT_NPC_FLAG_FLIGHTMASTER)
                nodeName += " flightMaster";
            else if (npcFlags & UNIT_NPC_FLAG_SPIRITHEALER)
                nodeName += " spirithealer";
            else if (npcFlags & UNIT_NPC_FLAG_SPIRITGUIDE)
                nodeName += " spiritguide";

            TravelNodeMap::instance().addNode(guidP, nodeName, true, true);
        }
        else if (cInfo->rank == CREATURE_ELITE_WORLDBOSS)
        {
            TravelNodeMap::instance().addNode(guidP, cInfo->Name, true, true);
        }
        else if (cInfo->rank == CREATURE_ELITE_ELITE && !guidP.isOverworld())
        {
            // Instance elites: keep one node per entry, and drop the entry entirely once it has
            // more than one spawn (ambiguous location).
            if (bossMap.find(cInfo->Entry) == bossMap.end())
                bossMap[cInfo->Entry] = std::make_pair(cInfo, guidP);
            else if (bossMap[cInfo->Entry].second)
                bossMap[cInfo->Entry] = std::make_pair(nullptr, WorldPosition());
        }
    }

    for (auto& boss : bossMap)
    {
        WorldPosition guidP = boss.second.second;
        if (!guidP)
            continue;

        CreatureTemplate const* cInfo = boss.second.first;
        if (!cInfo)
            continue;

        TravelNodeMap::instance().addNode(guidP, cInfo->Name, true, true);
    }
}

void TravelNodeMap::generateStartNodes()
{
    // Upstream uses AC sRaceMgr; LoA has no race manager, so iterate the DBC race range and name
    // the node after the race that owns the start position.
    std::map<uint8, std::string> startNames;
    startNames[RACE_HUMAN] = "Human";
    startNames[RACE_ORC] = "Orc and Troll";
    startNames[RACE_DWARF] = "Dwarf and Gnome";
    startNames[RACE_NIGHTELF] = "Night Elf";
    startNames[RACE_UNDEAD_PLAYER] = "Undead";
    startNames[RACE_TAUREN] = "Tauren";
    startNames[RACE_GNOME] = "Dwarf and Gnome";
    startNames[RACE_TROLL] = "Orc and Troll";
    startNames[RACE_GOBLIN] = "Goblin";
    startNames[RACE_BLOODELF] = "Blood Elf";
    startNames[RACE_DRAENEI] = "Draenei";
    startNames[RACE_WORGEN] = "Worgen";
    startNames[RACE_PANDAREN_NEUTRAL] = "Pandaren";
    startNames[RACE_PANDAREN_ALLIANCE] = "Pandaren";
    startNames[RACE_PANDAREN_HORDE] = "Pandaren";

    for (uint32 i = 0; i < MAX_RACES; i++)
    {
        for (uint32 j = 0; j < MAX_CLASSES; j++)
        {
            PlayerInfo const* info = sObjectMgr->GetPlayerInfo(i, j);

            if (!info)
                continue;

            WorldPosition pos(info->mapId, info->positionX, info->positionY, info->positionZ, info->orientation);

            auto nameItr = startNames.find(uint8(i));
            std::string const nodeName =
                (nameItr != startNames.end() ? nameItr->second : pos.getAreaName(false)) + " start";

            TravelNodeMap::instance().addNode(pos, nodeName, true, true);

            break;
        }
    }
}

void TravelNodeMap::generateAreaTriggerNodes()
{
    // AreaTriggerStruct holds only the teleport *target*; the trigger own position comes from AreaTrigger.dbc
    // (upstream AC keeps both in sObjectMgr->GetAreaTrigger()). SkyFire has no accessor for the whole teleport store,
    // and every teleport used here needs its DBC row anyway, so the loops walk the DBC rows and ask for the target.
    auto triggerPosition = [](uint32 triggerId, WorldPosition& out) -> bool
    {
        AreaTriggerEntry const* atEntry = sAreaTriggerStore.LookupEntry(triggerId);
        if (!atEntry)
            return false;

        out = WorldPosition(atEntry->mapid, atEntry->x, atEntry->y, atEntry->z, 0.0f);
        return true;
    };

    auto nodeNameFor = [](WorldPosition& inPos, WorldPosition& outPos) -> std::string
    {
        if (!outPos.isOverworld())
            return outPos.getAreaName(false) + " entrance";
        if (!inPos.isOverworld())
            return inPos.getAreaName(false) + " exit";
        return inPos.getAreaName(false) + " portal";
    };

    // Entrance nodes (the trigger side).
    for (uint32 triggerId = 0; triggerId < sAreaTriggerStore.GetNumRows(); ++triggerId)
    {
        AreaTriggerStruct const* target = sObjectMgr->GetAreaTrigger(triggerId);
        if (!target)
            continue;

        AreaTriggerStruct const& atTarget = *target;

        WorldPosition inPos;
        if (!triggerPosition(triggerId, inPos))
            continue;

        WorldPosition outPos(atTarget.target_mapId, atTarget.target_X, atTarget.target_Y, atTarget.target_Z,
                             atTarget.target_Orientation);

        TravelNodeMap::instance().addNode(inPos, nodeNameFor(inPos, outPos), true, true);
    }

    // Exit nodes (the destination side) plus the portal link between them.
    for (uint32 triggerId = 0; triggerId < sAreaTriggerStore.GetNumRows(); ++triggerId)
    {
        AreaTriggerStruct const* target = sObjectMgr->GetAreaTrigger(triggerId);
        if (!target)
            continue;

        AreaTriggerStruct const& atTarget = *target;

        WorldPosition inPos;
        if (!triggerPosition(triggerId, inPos))
            continue;

        WorldPosition outPos(atTarget.target_mapId, atTarget.target_X, atTarget.target_Y, atTarget.target_Z,
                             atTarget.target_Orientation);

        std::string const nodeName = nodeNameFor(inPos, outPos);

        TravelNode* outNode = TravelNodeMap::instance().addNode(outPos, nodeName, true, true);
        TravelNode* inNode = TravelNodeMap::instance().getNode(inPos, nullptr, 5.0f);

        if (outNode && inNode)
        {
            TravelNodePath travelPath(0.1f, 3.0f, (uint8)TravelNodePathType::portal, triggerId, true);
            travelPath.setPath({*inNode->getPosition(), *outNode->getPosition()});
            inNode->setPathTo(outNode, travelPath);
        }
    }
}

namespace
{
    // BT-788: the transports the core spawns on a continent (`transports` table). Empty when the query fails, and then
    // callers must not judge any transport by it.
    std::unordered_set<uint32> LoadSpawnedTransportEntries()
    {
        std::unordered_set<uint32> spawned;
        if (QueryResult result = WorldDatabase.Query("SELECT entry FROM transports"))
        {
            do
            {
                spawned.insert(result->Fetch()[0].GetUInt32());
            } while (result->NextRow());
        }
        return spawned;
    }

    // Does the boat or zeppelin `entry` run at a stop on `mapId`? A stop of a transport the core never spawns is a dock
    // nobody can board from (Moonspray 176244: the boat of the Rut'theran dock is gone since 4.0).
    bool TransportRunsAt(uint32 entry, uint32 mapId, std::unordered_set<uint32> const& spawned)
    {
        if (spawned.empty())
            return true;
        GameObjectTemplate const* go = sObjectMgr->GetGameObjectTemplate(entry);
        if (!go)
            return true;
        MapEntry const* mapEntry = sMapStore.LookupEntry(mapId);
        return TransportDockPolicy::RunsOnThisCore(go->type == GAMEOBJECT_TYPE_MO_TRANSPORT,
                                                   mapEntry && mapEntry->Instanceable(), spawned.count(entry) > 0);
    }
}  // namespace

void TravelNodeMap::generateTransportNodes()
{
    std::unordered_set<uint32> const spawned = LoadSpawnedTransportEntries();
    for (auto const& itr : *sObjectMgr->GetGameObjectTemplates())
    {
        GameObjectTemplate const* data = &itr.second;
        if (!data || (data->type != GAMEOBJECT_TYPE_TRANSPORT && data->type != GAMEOBJECT_TYPE_MO_TRANSPORT))
            continue;

        uint32 pathId = data->moTransport.taxiPathId;
        float moveSpeed = float(data->moTransport.moveSpeed);
        if (moveSpeed <= 0.0f)
            continue;

        if (pathId >= sTaxiPathNodesByPath.size())
            continue;

        TaxiPathNodeList const& path = sTaxiPathNodesByPath[pathId];

        // Keep only transports with taxi paths (boats/zeppelins).
        if (path.empty())
            continue;

        std::vector<WorldPosition> ppath;
        TravelNode* prevNode = nullptr;

        // Loop over the path and connect stop locations.
        // TaxiPathNodeList is an indexed Path<> container, not a range.
        for (size_t i = 0; i < path.size(); ++i)
        {
            TaxiPathNodeEntry const& p = path[i];
            WorldPosition pos = WorldPosition(p.mapid, p.x, p.y, p.z, 0);

            if (prevNode)
                ppath.push_back(pos);

            if (p.delay > 0)
            {
                if (!TransportRunsAt(itr.first, p.mapid, spawned))
                {
                    SF_LOG_INFO("playerbots", "-Transport %u '%s' is not spawned on this core: no stop node at (%.1f,%.1f,%.1f) map %u",
                                itr.first, data->name.c_str(), p.x, p.y, p.z, uint32(p.mapid));
                    continue;
                }
                TravelNode* node = TravelNodeMap::instance().addNode(pos, data->name, true, true, true, itr.first);
                if (!node)
                    continue;

                if (!prevNode)
                {
                    ppath.push_back(pos);
                }
                else
                {
                    TravelNodePath travelPath(0.1f, 0.0f, (uint8)TravelNodePathType::transport, itr.first, true);
                    travelPath.setPathAndCost(ppath, moveSpeed);
                    node->setPathTo(prevNode, travelPath);
                    ppath.clear();
                    ppath.push_back(pos);
                }

                prevNode = node;
            }
        }

        if (!prevNode)
            continue;

        // Continue from start until the first stop and connect back to the end.
        for (size_t i = 0; i < path.size(); ++i)
        {
            TaxiPathNodeEntry const& p = path[i];
            WorldPosition pos = WorldPosition(p.mapid, p.x, p.y, p.z, 0);
            ppath.push_back(pos);

            if (p.delay > 0)
            {
                TravelNode* node = TravelNodeMap::instance().getNode(pos, nullptr, 5.0f);

                if (node && node != prevNode)
                {
                    TravelNodePath travelPath(0.1f, 0.0f, (uint8)TravelNodePathType::transport, itr.first, true);
                    travelPath.setPathAndCost(ppath, moveSpeed);

                    node->setPathTo(prevNode, travelPath);
                }
            }
        }
        ppath.clear();
    }
}

void TravelNodeMap::generateZoneMeanNodes()
{
    // Upstream takes these from TravelMgr::exploreLocs, which the lean LoA TravelMgr does not
    // carry. Rebuild the same thing here: the mean centroid of the creature spawns in every
    // explorable area, preferring points that are not under water.
    std::unordered_map<uint32, std::vector<WorldPosition>> areaPoints;

    for (auto const& itr : sObjectMgr->GetAllCreatureData())
    {
        CreatureData const& creatureData = itr.second;

        WorldPosition point(creatureData.mapid, creatureData.posX, creatureData.posY, creatureData.posZ,
                            creatureData.orientation);

        AreaTableEntry const* area = point.getArea();
        if (!area || !area->m_AreaBit)
            continue;

        areaPoints[area->m_ID].push_back(point);
    }

    for (auto& areaItr : areaPoints)
    {
        std::vector<WorldPosition*> points;
        for (WorldPosition& p : areaItr.second)
            if (!p.isUnderWater())
                points.push_back(&p);

        if (points.empty())
            for (WorldPosition& p : areaItr.second)
                points.push_back(&p);

        if (points.empty())
            continue;

        WorldPosition pos = WorldPosition(points, WP_MEAN_CENTROID);

        TravelNodeMap::instance().addNode(pos, pos.getAreaName(), true, true, false);
    }
}

void TravelNodeMap::generateNodes()
{
    SF_LOG_INFO("playerbots", "-Generating Start nodes");
    generateStartNodes();
    SF_LOG_INFO("playerbots", "-Generating npc nodes");
    generateNpcNodes();
    SF_LOG_INFO("playerbots", "-Generating area trigger nodes");
    generateAreaTriggerNodes();
    SF_LOG_INFO("playerbots", "-Generating transport nodes");
    generateTransportNodes();
    SF_LOG_INFO("playerbots", "-Generating zone mean nodes");
    generateZoneMeanNodes();
}

void TravelNodeMap::generateWalkPaths()
{
    // BT-418: how many of the nearest nodes within 2,000 yd each node tries to walk to. AC tries every node in that range,
    // which only works for its offline generation; with the navmesh walk below, about 6,000 nodes against all their
    // neighbours would hold the startup for hours. The nearest ones are enough for a connected graph.
    constexpr size_t WALK_LINK_NEIGHBOURS = 10;
    constexpr float WALK_LINK_RANGE = 2000.0f;

    std::map<uint32, bool> nodeMaps;

    for (auto& startNode : TravelNodeMap::instance().getNodes())
    {
        nodeMaps[startNode->getMapId()] = true;
    }

    uint32 const startedAt = getMSTime();
    uint32 tries = 0;
    // BT-418: without a unit getPathStepFrom found no path at all, so no walk link was ever built (1,490 nodes and 131
    // links on 2026-11-18, all taxi and transport). The scope lets it walk the navmesh directly; each map gives its
    // tiles back before the next one loads.
    TravelNavMesh::Begin();
    for (auto& map : nodeMaps)
    {
        for (auto& startNode : TravelNodeMap::instance().getNodes(WorldPosition(map.first, 1, 1)))
        {
            if (startNode->isLinked())
                continue;

            size_t tried = 0;
            for (auto& endNode : TravelNodeMap::instance().getNodes(*startNode->getPosition(), WALK_LINK_RANGE))
            {
                if (tried >= WALK_LINK_NEIGHBOURS)
                    break;

                if (startNode == endNode)
                    continue;

                if (startNode->getMapId() != endNode->getMapId())
                    continue;

                ++tried;
                if (startNode->hasCompletePathTo(endNode))
                    continue;

                startNode->buildPath(endNode, nullptr, false);
                ++tries;
            }

            startNode->setLinked(true);
        }
        TravelNavMesh::EndMap(map.first);
    }
    TravelNavMesh::End();

    uint32 links = 0;
    for (TravelNode* node : TravelNodeMap::instance().getNodes())
        links += uint32(node->getLinks()->size());

    SF_LOG_INFO("playerbots", ">> Generated paths for %u nodes: %u walk tries, %u links (%u ms).",
                uint32(TravelNodeMap::instance().getNodes().size()), tries, links, GetMSTimeDiffToNow(startedAt));
}

void TravelNodeMap::generateTaxiPaths()
{
    for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
    {
        TaxiPathEntry const* taxiPath = sTaxiPathStore.LookupEntry(i);

        if (!taxiPath)
            continue;

        TaxiNodesEntry const* startTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->from);

        if (!startTaxiNode)
            continue;

        TaxiNodesEntry const* endTaxiNode = sTaxiNodesStore.LookupEntry(taxiPath->to);

        if (!endTaxiNode)
            continue;

        if (taxiPath->ID >= sTaxiPathNodesByPath.size())
        {
            SF_LOG_ERROR("playerbots", "Travel nodes: skipping taxi path %u: path index is out of bounds",
                         taxiPath->ID);
            continue;
        }

        TaxiPathNodeList const& nodes = sTaxiPathNodesByPath[taxiPath->ID];

        if (nodes.empty())
            continue;

        WorldPosition startPos(startTaxiNode->map_id, startTaxiNode->x, startTaxiNode->y, startTaxiNode->z);
        WorldPosition endPos(endTaxiNode->map_id, endTaxiNode->x, endTaxiNode->y, endTaxiNode->z);

        TravelNode* startNode = TravelNodeMap::instance().getNode(startPos, nullptr, 15.0f);
        TravelNode* endNode = TravelNodeMap::instance().getNode(endPos, nullptr, 15.0f);

        if (!startNode || !endNode)
            continue;

        std::vector<WorldPosition> ppath;

        for (size_t n = 0; n < nodes.size(); ++n)
        {
            TaxiPathNodeEntry const& node = nodes[n];
            ppath.push_back(WorldPosition(node.mapid, node.x, node.y, node.z, 0.0f));
        }

        float totalTime = startPos.getPathLength(ppath) / (450 * 8.0f);

        TravelNodePath travelPath(0.1f, totalTime, (uint8)TravelNodePathType::flightPath, i, true);
        travelPath.setPath(ppath);

        startNode->setPathTo(endNode, travelPath);
    }
}

void TravelNodeMap::removeLowNodes()
{
    std::vector<TravelNode*> goodNodes;
    std::vector<TravelNode*> remNodes;
    std::unordered_set<TravelNode*> nodesToRemove;
    for (auto& node : TravelNodeMap::instance().getNodes())
    {
        if (!node->getPosition()->isOverworld())
            continue;

        if (std::find(goodNodes.begin(), goodNodes.end(), node) != goodNodes.end())
            continue;

        if (std::find(remNodes.begin(), remNodes.end(), node) != remNodes.end())
            continue;

        std::vector<TravelNode*> nodes = node->getNodeMap(true);

        if (nodes.size() < 5)
        {
            for (TravelNode* candidate : nodes)
                if (nodesToRemove.insert(candidate).second)
                    remNodes.push_back(candidate);
        }
        else
            goodNodes.insert(goodNodes.end(), nodes.begin(), nodes.end());
    }

    for (auto& node : remNodes)
        TravelNodeMap::instance().removeNode(node);
}

void TravelNodeMap::removeUselessPaths()
{
    // Clean up node links
    for (auto& startNode : TravelNodeMap::instance().getNodes())
    {
        for (auto& path : *startNode->getPaths())
            if (path.second.getComplete() && startNode->hasLinkTo(path.first))
                ASSERT(true);
    }
    uint32 it = 0/*, rem = 0*/; //rem not used in this scope, (shadowing) fragment marked for removal.
    while (true)
    {
        uint32 rem = 0;
        // Clean up node links
        for (auto& startNode : TravelNodeMap::instance().getNodes())
        {
            if (startNode->cropUselessLinks())
                rem++;
        }

        if (!rem)
            break;

        hasToSave = true;

        it++;

        SF_LOG_INFO("playerbots", "Iteration %u, removed %u", it, rem);
    }
}

void TravelNodeMap::calculatePathCosts()
{
    for (auto& startNode : TravelNodeMap::instance().getNodes())
    {
        for (auto& path : *startNode->getLinks())
        {
            TravelNodePath* nodePath = path.second;

            if (path.second->getPathType() != TravelNodePathType::walk)
                continue;

            if (nodePath->getCalculated())
                continue;

            nodePath->calculateCost();
        }
    }

    SF_LOG_INFO("playerbots", ">> Calculated pathcost for %u nodes.", uint32(TravelNodeMap::instance().getNodes().size()));
}

void TravelNodeMap::generatePaths()
{
    SF_LOG_INFO("playerbots", "-Calculating walkable paths");
    generateWalkPaths();
    SF_LOG_INFO("playerbots", "-Removing useless nodes");
    removeLowNodes();
    SF_LOG_INFO("playerbots", "-Removing useless paths");
    removeUselessPaths();
    SF_LOG_INFO("playerbots", "-Calculating path costs");
    calculatePathCosts();
    SF_LOG_INFO("playerbots", "-Generating taxi paths");
    generateTaxiPaths();
}

void TravelNodeMap::generateAll()
{
    if (hasToFullGen)
        generateNodes();

    SF_LOG_INFO("playerbots", "-Calculating mapoffset");
    calcMapOffset();

    SF_LOG_INFO("playerbots", "-Generating maptransfers");
    sTravelMgr.loadMapTransfers();

    if (hasToGen || hasToFullGen)
    {
        generatePaths();
        hasToGen = false;
        hasToFullGen = false;
        hasToSave = true;
    }
}

void TravelNodeMap::printMap()
{
    if (!sPlayerbotAIConfig->hasLog("travelNodes.csv") && !sPlayerbotAIConfig->hasLog("travelPaths.csv"))
        return;

    printf("\r [Qgis] \r\x3D");
    fflush(stdout);

    sPlayerbotAIConfig->openLog("travelNodes.csv", "w");
    sPlayerbotAIConfig->openLog("travelPaths.csv", "w");

    std::vector<TravelNode*> anodes = getNodes();

    //uint32 nr = 0; //not used, line marked for removal.

    for (auto& node : anodes)
    {
        node->print(false);
    }
}

void TravelNodeMap::printNodeStore()
{
    std::string const nodeStore = "TravelNodeStore.h";

    if (!sPlayerbotAIConfig->hasLog(nodeStore))
        return;

    printf("\r [Map] \r\x3D");
    fflush(stdout);

    sPlayerbotAIConfig->openLog(nodeStore, "w");

    std::unordered_map<TravelNode*, uint32> saveNodes;

    std::vector<TravelNode*> anodes = getNodes();

    sPlayerbotAIConfig->log(nodeStore, "#pragma once");
    sPlayerbotAIConfig->log(nodeStore, "#include \"TravelMgr.h\"");
    sPlayerbotAIConfig->log(nodeStore, "class TravelNodeStore");
    sPlayerbotAIConfig->log(nodeStore, "    {");
    sPlayerbotAIConfig->log(nodeStore, "    public:");
    sPlayerbotAIConfig->log(nodeStore, "    static void loadNodes()");
    sPlayerbotAIConfig->log(nodeStore, "    {");
    sPlayerbotAIConfig->log(nodeStore, "        TravelNode** nodes = new TravelNode*[%zu];", anodes.size());

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        std::ostringstream out;

        std::string name = node->getName();
        name.erase(remove(name.begin(), name.end(), '\"'), name.end());

        //        struct addNode {uint32 node; WorldPosition point; std::string const name; bool isPortal; bool
        //        isTransport; uint32 transportId; };
        out << std::fixed << std::setprecision(2) << "        addNodes.push_back(addNode{" << i << ",";
        out << "WorldPosition(" << node->getMapId() << ", " << node->getX() << "f, " << node->getY() << "f, "
            << node->getZ() << "f, " << node->getO() << "f),";
        out << "\"" << name << "\"";
        if (node->isTransport())
            out << "," << (node->isTransport() ? "true" : "false") << "," << node->getTransportId();
        out << "});";

        /*
                out << std::fixed << std::setprecision(2) << "        nodes[" << i << "] =
           TravelNodeMap::instance().addNode(&WorldPosition(" << node->getMapId() << "," << node->getX() << "f," << node->getY()
           << "f," << node->getZ() << "f,"<< node->getO() <<"f), \""
                    << name << "\", " << (node->isImportant() ? "true" : "false") << ", true";
                if (node->isTransport())
                    out << "," << (node->isTransport() ? "true" : "false") << "," << node->getTransportId();

                out << ");";
                */
        sPlayerbotAIConfig->log(nodeStore, out.str().c_str());

        saveNodes.insert(std::make_pair(node, i));
    }

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        for (auto& Link : *node->getLinks())
        {
            std::ostringstream out;

            //        struct linkNode { uint32 node1; uint32 node2; float distance; float extraCost; bool isPortal; bool
            //        isTransport; uint32 maxLevelMob; uint32 maxLevelAlliance; uint32 maxLevelHorde; float
            //        swimDistance; };

            out << std::fixed << std::setprecision(2) << "        linkNodes3.push_back(linkNode3{" << i << ","
                << saveNodes.find(Link.first)->second << ",";
            out << Link.second->print() << "});";

            // out << std::fixed << std::setprecision(1) << "        nodes[" << i << "]->setPathTo(nodes[" <<
            // saveNodes.find(Link.first)->second << "],TravelNodePath("; out << Link.second->print() << "), true);";
            sPlayerbotAIConfig->log(nodeStore, out.str().c_str());
        }
    }

    sPlayerbotAIConfig->log(nodeStore, "    }");
    sPlayerbotAIConfig->log(nodeStore, "};");

    printf("\r [Done] \r\x3D");
    fflush(stdout);
}

void TravelNodeMap::saveNodeStore()
{
    if (!hasToSave)
        return;

    hasToSave = false;

    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();

    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE));
    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_LINK));
    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_PATH));

    std::unordered_map<TravelNode*, uint32> saveNodes;
    m_nodeIds.clear();
    std::vector<TravelNode*> anodes = TravelNodeMap::instance().getNodes();

    for (uint32 i = 0; i < anodes.size(); i++)
    {
        TravelNode* node = anodes[i];

        std::string name = node->getName();
        name.erase(remove(name.begin(), name.end(), '\''), name.end());

        PlayerbotsPreparedStatement* stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_TRAVELNODE);
        stmt->setUInt32(0, i);
        stmt->setString(1, name);
        stmt->setUInt32(2, node->getMapId());
        stmt->setFloat(3, node->getX());
        stmt->setFloat(4, node->getY());
        stmt->setFloat(5, node->getZ());
        stmt->setBool(6, node->isLinked());
        trans->Append(stmt);

        saveNodes.insert(std::make_pair(node, i));
        m_nodeIds[i] = node;
    }

    SF_LOG_INFO("playerbots", ">> Saved %u travelNodes.", uint32(anodes.size()));

    {
        uint32 paths = 0, points = 0;
        for (uint32 i = 0; i < anodes.size(); i++)
        {
            TravelNode* node = anodes[i];

            for (auto& link : *node->getLinks())
            {
                TravelNodePath* path = link.second;

                PlayerbotsPreparedStatement* stmt =
                    PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_TRAVELNODE_LINK);
                stmt->setUInt32(0, i);
                stmt->setUInt32(1, saveNodes.find(link.first)->second);
                stmt->setUInt8(2, static_cast<uint8>(path->getPathType()));
                stmt->setUInt32(3, path->getPathObject());
                stmt->setFloat(4, path->getDistance());
                stmt->setFloat(5, path->getSwimDistance());
                stmt->setFloat(6, path->getExtraCost());
                stmt->setBool(7, path->getCalculated());
                stmt->setUInt8(8, path->getMaxLevelCreature()[0]);
                stmt->setUInt8(9, path->getMaxLevelCreature()[1]);
                stmt->setUInt8(10, path->getMaxLevelCreature()[2]);
                trans->Append(stmt);

                paths++;

                std::vector<WorldPosition> ppath = path->getPath();

                for (uint32 j = 0; j < ppath.size(); j++)
                {
                    WorldPosition point = ppath[j];

                    PlayerbotsPreparedStatement* stmt =
                        PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_TRAVELNODE_PATH);
                    stmt->setUInt32(0, i);
                    stmt->setUInt32(1, saveNodes.find(link.first)->second);
                    stmt->setUInt32(2, j);
                    stmt->setUInt32(3, point.GetMapId());
                    stmt->setFloat(4, point.GetPositionX());
                    stmt->setFloat(5, point.GetPositionY());
                    stmt->setFloat(6, point.GetPositionZ());
                    trans->Append(stmt);

                    points++;
                }
            }
        }

        SF_LOG_INFO("playerbots", ">> Saved %u travelNode Paths, %u points.", paths, points);
    }

    PlayerbotsDatabase.CommitTransaction(trans);
}

namespace
{
    // #218 / #787 (beyond AC, read-only diagnostic): the stored graph is AC's 3.3.5 data (see LoadOrGenerate below),
    // so its boat / zeppelin stops are the WotLK TaxiPathNode stops. 4.0 moved several (the Orgrimmar zeppelin towers,
    // Menethil, Auberdine -> Rut'theran) and dropped some ships (no `transports` row: never spawned). One line per stop
    // node that is not within 5 yd (2D) of a 5.4.8 stop of its transport on its map, or whose transport is not spawned
    // on a continent here, plus a summary line. The graph is not changed; the stored rows are corrected by
    // data/sql/playerbots/updates/db_playerbots/2026_10_15_00.sql (expected after it: 0 off-stop, 0 not spawned).
    // Instance maps are skipped: their transports (ICC gunships) are created by scripts, not from `transports`.
    void AuditTransportStops(std::vector<TravelNode*> const& allNodes)
    {
        std::unordered_set<uint32> const spawned = LoadSpawnedTransportEntries();

        uint32 stops = 0, offStop = 0, notSpawned = 0;
        for (TravelNode* node : allNodes)
        {
            uint32 entry = 0;
            for (auto const& link : *node->getLinks())
            {
                if (link.second->getPathType() == TravelNodePathType::transport)
                {
                    entry = link.second->getPathObject();
                    break;
                }
            }
            if (!entry)
                continue;

            GameObjectTemplate const* go = sObjectMgr->GetGameObjectTemplate(entry);
            if (!go || go->type != GAMEOBJECT_TYPE_MO_TRANSPORT)
                continue;
            MapEntry const* mapEntry = sMapStore.LookupEntry(node->getMapId());
            if (!mapEntry || mapEntry->Instanceable())
                continue;

            ++stops;
            if (!spawned.count(entry))
            {
                ++notSpawned;
                SF_LOG_INFO("playerbots", "[TRAVELNODE] stop '%s' map %u (%.1f,%.1f,%.1f): transport %u is not spawned on this core (no `transports` row)",
                            node->getName().c_str(), node->getMapId(), node->getX(), node->getY(), node->getZ(), entry);
                continue;
            }

            float best = -1.0f, bx = 0.0f, by = 0.0f, bz = 0.0f;
            uint32 const pathId = go->moTransport.taxiPathId;
            if (pathId < sTaxiPathNodesByPath.size())
            {
                TaxiPathNodeList const& path = sTaxiPathNodesByPath[pathId];
                for (size_t i = 0; i < path.size(); ++i)
                {
                    TaxiPathNodeEntry const& p = path[i];
                    if (!p.delay || p.mapid != node->getMapId())
                        continue;
                    float const d = std::hypot(p.x - node->getX(), p.y - node->getY());
                    if (best < 0.0f || d < best)
                    {
                        best = d;
                        bx = p.x;
                        by = p.y;
                        bz = p.z;
                    }
                }
            }
            if (best < 0.0f || best > 5.0f)
            {
                ++offStop;
                SF_LOG_INFO("playerbots", "[TRAVELNODE] stop '%s' map %u (%.1f,%.1f,%.1f) transport %u: %.0f yd from its nearest 5.4.8 stop (%.1f,%.1f,%.1f)",
                            node->getName().c_str(), node->getMapId(), node->getX(), node->getY(), node->getZ(), entry, best,
                            bx, by, bz);
            }
        }
        SF_LOG_INFO("playerbots", ">> Travel node transport stops: %u boat/zeppelin stops, %u off a 5.4.8 stop, %u of transports not spawned",
                    stops, offStop, notSpawned);
    }
}  // namespace

void TravelNodeMap::loadNodeStore()
{
    std::string const query = "SELECT id, name, map_id, x, y, z, linked FROM playerbots_travelnode";

    std::unordered_map<uint32, TravelNode*> saveNodes;
    m_nodeIds.clear();
    // BT-788: the stored graph keeps the stops of transports this core does not spawn (the store is only rebuilt when the
    // data version changes), so their links are left out here. The nodes stay as isolated points.
    std::unordered_set<uint32> const spawnedTransports = LoadSpawnedTransportEntries();
    uint32 prunedTransportLinks = 0;

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE)))
        {
            do
            {
                Field* fields = result->Fetch();

                TravelNode* node = addNode(WorldPosition(fields[2].GetUInt32(), fields[3].GetFloat(),
                                                         fields[4].GetFloat(), fields[5].GetFloat()),
                                           fields[1].GetString(), true);

                if (fields[6].GetBool())
                    node->setLinked(true);
                else
                    hasToGen = true;

                saveNodes.insert(std::make_pair(fields[0].GetUInt32(), node));
                m_nodeIds[fields[0].GetUInt32()] = node;

            } while (result->NextRow());

            SF_LOG_INFO("playerbots", ">> Loaded %u travelNodes.", uint32(saveNodes.size()));
        }
        else
        {
            hasToFullGen = true;
            SF_LOG_ERROR("playerbots", ">> Error loading travelNodes.");
        }
    }

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE_LINK)))
        {
            do
            {
                Field* fields = result->Fetch();

                TravelNode* startNode = saveNodes.find(fields[0].GetUInt32())->second;
                TravelNode* endNode = saveNodes.find(fields[1].GetUInt32())->second;

                if (!startNode || !endNode)
                    continue;

                if (fields[2].GetUInt8() == uint8(TravelNodePathType::transport) &&
                    !TransportRunsAt(uint32(fields[3].GetUInt64()), startNode->getMapId(), spawnedTransports))
                {
                    ++prunedTransportLinks;
                    continue;
                }

                startNode->setPathTo(
                    endNode,
                    TravelNodePath(fields[4].GetFloat(), fields[6].GetFloat(), fields[2].GetUInt8(),
                                   fields[3].GetUInt64(), fields[7].GetBool(),
                                   {fields[8].GetUInt8(), fields[9].GetUInt8(), fields[10].GetUInt8()},
                                   fields[5].GetFloat()),
                    true);

                if (!fields[7].GetBool())
                    hasToGen = true;

            } while (result->NextRow());

            SF_LOG_INFO("playerbots", ">> Loaded " UI64FMTD " travelNode paths (%u links of transports that are not spawned left out).",
                        result->GetRowCount(), prunedTransportLinks);
        }
        else
        {
            SF_LOG_ERROR("playerbots", ">> Error loading travelNode links.");
        }
    }

    {
        size_t links = 0, isolated = 0;
        for (TravelNode* node : m_nodes)
        {
            size_t const n = node->getLinks()->size();
            links += n;
            if (n == 0)
                ++isolated;
        }
        SF_LOG_INFO("playerbots", ">> Travel node graph in memory: %u nodes, %u links, %u isolated",
                    uint32(m_nodes.size()), uint32(links), uint32(isolated));
    }

    {
        if (PreparedQueryResult result =
                PlayerbotsDatabase.Query(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_TRAVELNODE_PATH)))
        {
            do
            {
                Field* fields = result->Fetch();

                TravelNode* startNode = saveNodes.find(fields[0].GetUInt32())->second;
                TravelNode* endNode = saveNodes.find(fields[1].GetUInt32())->second;

                if (!startNode || !endNode || !startNode->hasPathTo(endNode))
                    continue;

                TravelNodePath* path = startNode->getPathTo(endNode);

                std::vector<WorldPosition> ppath = path->getPath();
                ppath.push_back(WorldPosition(fields[3].GetUInt32(), fields[4].GetFloat(), fields[5].GetFloat(),
                                              fields[6].GetFloat()));

                path->setPath(ppath);

                if (path->getCalculated())
                    path->setComplete(true);

            } while (result->NextRow());

            SF_LOG_INFO("playerbots", ">> Loaded " UI64FMTD " travelNode path points.", result->GetRowCount());
        }
        else
        {
            SF_LOG_ERROR("playerbots", ">> Error loading travelNode paths.");
        }
    }

    AuditTransportStops(m_nodes);  // #218 / #787: read-only, see above
}

// ---------------------------------------------------------------------------------------------
// LoA addition: boot-time load / regenerate / persist.
//
// Upstream mod-playerbots ships pre-generated 3.3.5 node data as SQL and only regenerates when a
// GM asks for it. This fork regenerates from the live 5.4.8 game data instead (decision on issue
// #32), so the graph always matches the DBC/map/spawn data the server actually runs, and no
// multi-megabyte SQL dump has to be carried in git.
//
// The version stamp lives in `playerbots_db_store` under guid 0, which is not a real bot guid, so
// it never collides with per-bot rows.
// ---------------------------------------------------------------------------------------------

namespace
{
    constexpr uint32 TRAVELNODE_STORE_GUID = 0;
    constexpr char const* TRAVELNODE_STORE_KEY = "travelnode_version";
}

std::string TravelNodeMap::ReadStoredDataVersion()
{
    PlayerbotsPreparedStatement* stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_DB_STORE);
    stmt->setUInt32(0, TRAVELNODE_STORE_GUID);

    PreparedQueryResult result = PlayerbotsDatabase.Query(stmt);
    if (!result)
        return "";

    do
    {
        Field* fields = result->Fetch();
        if (fields[0].GetString() == TRAVELNODE_STORE_KEY)
            return fields[1].GetString();
    } while (result->NextRow());

    return "";
}

void TravelNodeMap::WriteStoredDataVersion()
{
    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();

    PlayerbotsPreparedStatement* del = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_DB_STORE);
    del->setUInt32(0, TRAVELNODE_STORE_GUID);
    trans->Append(del);

    PlayerbotsPreparedStatement* ins = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_DB_STORE);
    ins->setUInt32(0, TRAVELNODE_STORE_GUID);
    ins->setString(1, TRAVELNODE_STORE_KEY);
    ins->setString(2, DATA_VERSION);
    trans->Append(ins);

    PlayerbotsDatabase.CommitTransaction(trans);
}

void TravelNodeMap::WipeNodeStore()
{
    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();
    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE));
    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_LINK));
    trans->Append(PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_TRAVELNODE_PATH));
    PlayerbotsDatabase.DirectCommitTransaction(trans);
}

void TravelNodeMap::LoadOrGenerate()
{
    uint32 const startedAt = getMSTime();

    SF_LOG_INFO("playerbots", "Travel nodes: reading stored version...");
    std::string const stored = ReadStoredDataVersion();
    SF_LOG_INFO("playerbots", "Travel nodes: stored version='%s' (this build '%s')",
                stored.empty() ? "<none>" : stored.c_str(), DATA_VERSION);

    if (stored != DATA_VERSION)
    {
        SF_LOG_INFO("playerbots",
                    "Travel nodes: stored data is '%s', this build generates '%s' - discarding and regenerating "
                    "from the live 5.4.8 game data. This is slow and only happens once.",
                    stored.empty() ? "<none / upstream 3.3.5>" : stored.c_str(), DATA_VERSION);

        WipeNodeStore();
        hasToFullGen = true;
    }
    else
    {
        SF_LOG_INFO("playerbots", "Travel nodes: loading node store...");
        loadNodeStore();
        SF_LOG_INFO("playerbots", "Travel nodes: node store loaded (%u nodes)", uint32(m_nodes.size()));
    }

    // Node generation and path costing both ask "what is spawned near this point" a great many
    // times; build the spawn index up front and drop it again afterwards.
    SF_LOG_INFO("playerbots", "Travel nodes: building spawn index...");
    sTravelMgr.GetSpawnIndex().Build();
    SF_LOG_INFO("playerbots", "Travel nodes: spawn index built");

    SF_LOG_INFO("playerbots", "Travel nodes: generateAll...");
    generateAll();
    SF_LOG_INFO("playerbots", "Travel nodes: generateAll done");

    sTravelMgr.GetSpawnIndex().Clear();

    if (hasToSave)
    {
        saveNodeStore();
        WriteStoredDataVersion();
#ifdef __GLIBC__
        // BT-418: the generation frees its spawn index, navmesh tiles and search scratch, but glibc keeps the freed heap,
        // so the first build 13 start sat at 7.5 GiB of the 8 GiB limit afterwards (the maintainer restarted it). Hand the free
        // pages back before the bots log in.
        malloc_trim(0);
#endif
    }

    uint32 links = 0;
    for (TravelNode* node : m_nodes)
        links += uint32(node->getLinks()->size());

    SF_LOG_INFO("playerbots", ">> Travel node map ready: %u nodes, %u links (%u ms)", uint32(m_nodes.size()), links,
                GetMSTimeDiffToNow(startedAt));
}

void TravelNodeMap::calcMapOffset()
{
    mapOffsets.push_back(std::make_pair(0, WorldPosition(0, 0, 0, 0, 0)));
    mapOffsets.push_back(std::make_pair(1, WorldPosition(1, -3680.0, 13670.0, 0, 0)));
    mapOffsets.push_back(std::make_pair(530, WorldPosition(530, 15000.0, -20000.0, 0, 0)));
    mapOffsets.push_back(std::make_pair(571, WorldPosition(571, 10000.0, 5000.0, 0, 0)));

    std::vector<uint32> mapIds;

    // #720: AC filters with isOverworld() here because its overworld set is exactly the four maps given a fixed
    // offset above. The fork's isOverworld() also holds the Cata/MoP open-world maps, which have no fixed offset, so
    // every map without one is laid out in the grid below (same result as AC for AC's maps).
    auto hasFixedOffset = [this](uint32 mapId)
    {
        for (auto const& offset : mapOffsets)
            if (offset.first == mapId)
                return true;
        return false;
    };

    for (auto& node : m_nodes)
    {
        if (!hasFixedOffset(node->getMapId()))
            if (std::find(mapIds.begin(), mapIds.end(), node->getMapId()) == mapIds.end())
                mapIds.push_back(node->getMapId());
    }

    std::sort(mapIds.begin(), mapIds.end());

    std::vector<WorldPosition> min, max;

    for (auto& mapId : mapIds)
    {
        bool doPush = true;
        for (auto& node : m_nodes)
        {
            if (node->getMapId() != mapId)
                continue;

            if (doPush)
            {
                min.push_back(*node->getPosition());
                max.push_back(*node->getPosition());
                doPush = false;
            }
            else
            {
                min.back().setX(std::min(min.back().GetPositionX(), node->getX()));
                min.back().setY(std::min(min.back().GetPositionY(), node->getY()));
                max.back().setX(std::max(max.back().GetPositionX(), node->getX()));
                max.back().setY(std::max(max.back().GetPositionY(), node->getY()));
            }
        }
    }

    WorldPosition curPos = WorldPosition(0, -13000, -13000, 0, 0);
    WorldPosition endPos = WorldPosition(0, 3000, -13000, 0, 0);

    uint32 i = 0;
    float maxY = 0;
    //+X -> -Y
    for (auto& mapId : mapIds)
    {
        mapOffsets.push_back(std::make_pair(
            mapId, WorldPosition(mapId, curPos.GetPositionX() - min[i].GetPositionX(),
                                 curPos.GetPositionY() - max[i].GetPositionY(), 0, 0)));

        maxY = std::max(maxY, (max[i].GetPositionY() - min[i].GetPositionY() + 500));
        curPos.setX(curPos.GetPositionX() + (max[i].GetPositionX() - min[i].GetPositionX() + 500));

        if (curPos.GetPositionX() > endPos.GetPositionX())
        {
            curPos.setY(curPos.GetPositionY() - maxY);
            curPos.setX(-13000);
        }

        i++;
    }
}

WorldPosition TravelNodeMap::getMapOffset(uint32 mapId)
{
    for (auto& offset : mapOffsets)
    {
        if (offset.first == mapId)
            return offset.second;
    }

    return WorldPosition(mapId, 0, 0, 0, 0);
}

// ============================================================
// TravelNodeMap taxi graph (BFS-based flight path lookup)
// ============================================================

void TravelNodeMap::InitTaxiGraph()
{
    BuildTaxiGraph();
    ComputeAllPaths();
}

std::vector<uint32> TravelNodeMap::FindTaxiPath(uint32 fromNode, uint32 toNode)
{
    if (fromNode == toNode)
        return {};

    TaxiNodesEntry const* startNode = sTaxiNodesStore.LookupEntry(fromNode);
    TaxiNodesEntry const* endNode = sTaxiNodesStore.LookupEntry(toNode);

    if (!startNode || !endNode)
        return {};

    auto cacheItr = taxiPathCache.find(fromNode);
    if (cacheItr == taxiPathCache.end())
        return {};

    auto toNodeItr = cacheItr->second.find(toNode);
    if (toNodeItr == cacheItr->second.end())
        return {};

    return toNodeItr->second;
}

void TravelNodeMap::BuildTaxiGraph()
{
    taxiGraph.clear();
    std::unordered_map<uint32, std::unordered_set<uint32>> tempGraph;
    for (uint32 i = 0; i < sTaxiPathStore.GetNumRows(); ++i)
    {
        TaxiPathEntry const* path = sTaxiPathStore.LookupEntry(i);
        if (!path)
            continue;

        if (path->to == 0 || path->to == uint32(-1))
            continue;

        tempGraph[path->from].insert(path->to);
    }
    for (auto const& [node, neighbors] : tempGraph)
        taxiGraph[node] = std::vector<uint32>(neighbors.begin(), neighbors.end());
}

void TravelNodeMap::ComputeAllPaths()
{
    std::set<uint32> allNodes;
    for (auto const& [source, neighbors] : taxiGraph)
    {
        allNodes.insert(source);
        allNodes.insert(neighbors.begin(), neighbors.end());
    }

    for (uint32 source : allNodes)
    {
        auto parentMap = BFS(source);

        for (uint32 target : allNodes)
        {
            if (source == target)
                continue;

            auto path = BuildPath(source, target, parentMap);
            if (!path.empty())
                taxiPathCache[source][target] = path;
        }
    }
}

std::unordered_map<uint32, uint32> TravelNodeMap::BFS(uint32 fromNode)
{
    std::queue<uint32> workQueue;
    std::unordered_set<uint32> visited;
    std::unordered_map<uint32, uint32> parentMap;

    workQueue.push(fromNode);
    visited.insert(fromNode);
    parentMap[fromNode] = 0;

    while (!workQueue.empty())
    {
        uint32 current = workQueue.front();
        workQueue.pop();

        auto graphItr = taxiGraph.find(current);
        if (graphItr == taxiGraph.end())
            continue;

        for (uint32 next : graphItr->second)
        {
            if (visited.count(next))
                continue;

            visited.insert(next);
            parentMap[next] = current;
            workQueue.push(next);
        }
    }
    return parentMap;
}

std::vector<uint32> TravelNodeMap::BuildPath(uint32 fromNode, uint32 toNode,
                                              std::unordered_map<uint32, uint32> const& parentMap)
{
    if (!parentMap.count(toNode))
        return {}; // unreachable

    std::vector<uint32> path;
    uint32 current = toNode;
    while (current != fromNode)
    {
        path.push_back(current);
        auto it = parentMap.find(current);
        if (it == parentMap.end() || it->second == 0)
            break;
        current = it->second;
    }

    path.push_back(fromNode);
    std::reverse(path.begin(), path.end());
    return path;
}

// Calculate on detached nodes: buildPath mutates both ends, including on failure and for transports.
std::string TravelNodeMap::calculateNamedLink(uint32 from, uint32 to, bool test)
{
    std::unique_lock<std::shared_timed_mutex> guard(m_nMapMtx);
    std::ostringstream out;
    out << "[TRAVELCALC] " << from << " -> " << to;
    auto first = m_nodeIds.find(from), last = m_nodeIds.find(to);
    if (first == m_nodeIds.end() || last == m_nodeIds.end() || first->second == last->second)
        return out.str() + " failure: node not found or nodes resolve to the same graph node";

    TravelNode* source = first->second;
    TravelNode* destination = last->second;
    for (auto const& entry : m_nodeIds)
        if ((entry.second == source && entry.first != from) ||
            (entry.second == destination && entry.first != to))
            return out.str() + " failure: node ID aliases another loaded node";
    if (source->getMapId() != destination->getMapId())
        return out.str() + " failure: nodes are on different maps";

    TravelNode start(source), end(destination);
    for (auto const& link : *source->getLinks())
        start.setPathTo(link.first, *link.second);
    for (auto const& link : *destination->getLinks())
        end.setPathTo(link.first, *link.second);

    struct NavScope
    {
        explicit NavScope(uint32 mapId) : map(mapId) { TravelNavMesh::Begin(); }
        ~NavScope() { TravelNavMesh::EndMap(map); TravelNavMesh::End(); }
        uint32 map;
    };
    TravelNodePath path;
    {
        NavScope scope(source->getMapId());
        TravelNodePath* built = start.buildPath(&end, nullptr, false);
        if (!built)
            return out.str() + " failure: no path";
        path = *built;
    }
    std::vector<WorldPosition> points = path.getPath();
    bool accepted = !points.empty() && path.getPathType() == TravelNodePathType::walk &&
        points.front().GetMapId() == source->getMapId() && points.back().GetMapId() == destination->getMapId() &&
        TravelCalcLink::Accepted(path.getComplete(), points.size(),
        source->getPosition()->distance(points.front()), destination->getPosition()->distance(points.back()));
    out << (accepted ? " success" : " failure") << " points=" << points.size() << " length=" << path.getDistance()
        << " type=" << static_cast<unsigned>(path.getPathType());
    if (!points.empty())
        out << " start=" << points.front().GetMapId() << ":" << points.front().GetPositionX() << ","
            << points.front().GetPositionY() << "," << points.front().GetPositionZ()
            << " end=" << points.back().GetMapId() << ":" << points.back().GetPositionX() << ","
            << points.back().GetPositionY() << "," << points.back().GetPositionZ();
    else
        out << " endpoints=none";
    if (!accepted || test)
        return out.str() + (test ? " test" : "");

    auto storageFailure = [&out](char const* reason)
    {
        std::string line = out.str();
        line.replace(line.find(" success"), 8, " failure");
        return line + reason;
    };

    // The travel tables are MyISAM, so the transaction is not atomic; one link is small, and the read-back below
    // reports a write that did not land in full before the in-memory link is published.
    PlayerbotsDatabaseTransaction trans = PlayerbotsDatabase.BeginTransaction();
    PlayerbotsPreparedStatement* stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_REP_ONE_TRAVELNODE_LINK);
    stmt->setUInt32(0, from); stmt->setUInt32(1, to); stmt->setFloat(2, path.getDistance());
    trans->Append(stmt);
    stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_DEL_ONE_TRAVELNODE_PATH);
    stmt->setUInt32(0, from); stmt->setUInt32(1, to);
    trans->Append(stmt);
    for (uint32 i = 0; i < points.size(); ++i)
    {
        stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_INS_ONE_TRAVELNODE_PATH);
        stmt->setUInt32(0, from); stmt->setUInt32(1, to); stmt->setUInt32(2, i);
        stmt->setUInt32(3, points[i].GetMapId());
        stmt->setFloat(4, points[i].GetPositionX()); stmt->setFloat(5, points[i].GetPositionY());
        stmt->setFloat(6, points[i].GetPositionZ());
        trans->Append(stmt);
    }
    PlayerbotsDatabase.DirectCommitTransaction(trans);

    // DirectCommitTransaction has no return value, so read back before publishing the in-memory link.
    stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_ONE_TRAVELNODE_LINK);
    stmt->setUInt32(0, from); stmt->setUInt32(1, to);
    PreparedQueryResult saved = PlayerbotsDatabase.Query(stmt);
    bool matches = saved && saved->Fetch()[0].GetUInt8() == 1 && saved->Fetch()[1].GetUInt32() == 0 &&
        saved->Fetch()[2].GetFloat() == path.getDistance() && saved->Fetch()[3].GetFloat() == 0 &&
        saved->Fetch()[4].GetFloat() == 0 && saved->Fetch()[5].GetBool() &&
        saved->Fetch()[6].GetUInt8() == 0 && saved->Fetch()[7].GetUInt8() == 0 && saved->Fetch()[8].GetUInt8() == 0;
    stmt = PlayerbotsDatabase.GetPreparedStatement(PLAYERBOTS_SEL_ONE_TRAVELNODE_PATH);
    stmt->setUInt32(0, from); stmt->setUInt32(1, to);
    PreparedQueryResult savedPoints = PlayerbotsDatabase.Query(stmt);
    matches = matches && savedPoints && savedPoints->GetRowCount() == points.size();
    if (matches)
    {
        for (size_t i = 0; i < points.size(); ++i)
        {
            Field* fields = savedPoints->Fetch();
            if (fields[0].GetUInt32() != i || fields[1].GetUInt32() != points[i].GetMapId() ||
                fields[2].GetFloat() != points[i].GetPositionX() || fields[3].GetFloat() != points[i].GetPositionY() ||
                fields[4].GetFloat() != points[i].GetPositionZ())
            {
                matches = false;
                break;
            }
            if (i + 1 < points.size())
                savedPoints->NextRow();
        }
    }
    if (!matches)
        return storageFailure(" storage unverified: database readback did not match; check the database before retrying");
    path.setCalculated();
    source->setPathTo(destination, path, true);
    for (TravelNode* node : m_nodes)
        node->clearRoutes();
    return out.str() + " stored";
}
