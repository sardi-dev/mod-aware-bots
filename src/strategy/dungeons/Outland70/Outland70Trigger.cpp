#include "Outland70Trigger.h"
#include "Outland70Shared.h"
#include "Playerbots.h"
bool Outland70Trigger::IsActive()
{
    return Outland70::Active(bot, getName());
}
