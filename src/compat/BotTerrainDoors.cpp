/*
 * This file is part of mod-aware-bots-548 (GPL-2.0-or-later, see LICENSE).
 */

#include "BotTerrain.h"

#include "DoorBarrierPolicy.h"

#include "CellImpl.h"
#include "GameObject.h"
#include "GameObjectModel.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "Map.h"
#include "Player.h"

namespace
{
// A door model can be wide (the Deadmines Iron Clad Door box is 9 yd across, the Utgarde Keep forge fire slab 59 yd long):
// the grid is searched this far around the hit for a door whose own model the ray cut.
constexpr float BOT_DOOR_SEARCH_RADIUS = 40.0f;

// The ray ends a little past the hit, so the model the ray hit first counts and one only behind it does not.
constexpr float BOT_DOOR_HIT_MARGIN = 0.5f;

class ClosedDoorOnRayCheck
{
public:
    ClosedDoorOnRayCheck(G3D::Vector3 const& from, G3D::Vector3 const& hit, uint32 phaseMask)
        : _from(from), _length((hit - from).magnitude() + BOT_DOOR_HIT_MARGIN), _phaseMask(phaseMask)
    {
        G3D::Vector3 const toHit = hit - from;
        _direction = toHit.magnitude() > 1e-6f ? toHit / toHit.magnitude() : G3D::Vector3(1.0f, 0.0f, 0.0f);
    }

    bool operator()(GameObject* go) const
    {
        if (go->GetGoType() != GAMEOBJECT_TYPE_DOOR || go->GetGoState() != GO_STATE_READY)
            return false;
        // No model in the dynamic tree, or collision off (open): it cannot have been the hit.
        GameObjectModel const* model = go->m_model;
        if (!model || !model->isEnabled())
            return false;
        GameObjectTemplate const* info = go->GetGOInfo();
        if (DoorBarrierPolicy::IsEffectDoodad(info ? info->name : std::string(), model->name))
            return false;
        float distance = _length;
        return model->intersectRay(G3D::Ray::fromOriginAndDirection(_from, _direction), distance, true, _phaseMask);
    }

private:
    G3D::Vector3 _from;
    G3D::Vector3 _direction;
    float _length;
    uint32 _phaseMask;
};
}

uint32 BotClosedDoorEntryOnRay(Player* bot, G3D::Vector3 const& from, G3D::Vector3 const& hit)
{
    if (!bot || !bot->IsInWorld())
        return 0;
    GameObject* door = nullptr;
    ClosedDoorOnRayCheck check(from, hit, bot->GetPhaseMask());
    Skyfire::GameObjectLastSearcher<ClosedDoorOnRayCheck> searcher(bot, door, check);
    bot->GetMap()->VisitGrid(hit.x, hit.y, BOT_DOOR_SEARCH_RADIUS, searcher);
    return door ? door->GetEntry() : 0;
}
