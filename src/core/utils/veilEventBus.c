#include "utils/veilEventBus.h"
#include "utils/veilExec.h"

#include <string.h>

static bool emitBusEvent(const VeilLayoutGestureBus *bus, VeilBusEventKind kind)
{
	if (bus != NULL && bus->publishFn != NULL)
	{
		return bus->publishFn(kind, bus->userData);
	}
	return veilEventBusPublish(kind);
}

const char *veilEventBusCommandName(VeilBusEventKind kind)
{
	switch (kind)
	{
		case VEIL_BUS_LAYOUT_TOGGLE:
			return "layout-toggle";
		case VEIL_BUS_LAYOUT_GESTURE_START:
			return "layout-gesture-start";
		case VEIL_BUS_LAYOUT_GESTURE_NEXT:
			return "layout-gesture-next";
		case VEIL_BUS_LAYOUT_GESTURE_END:
			return "layout-gesture-end";
	}
	return "";
}

bool veilEventBusParse(const char *rawCmd, VeilBusEventKind *outKind)
{
	if (rawCmd == NULL || rawCmd[0] == '\0' || outKind == NULL)
	{
		return false;
	}
	if (strcmp(rawCmd, "layout-toggle") == 0)
	{
		*outKind = VEIL_BUS_LAYOUT_TOGGLE;
		return true;
	}
	if (strcmp(rawCmd, "layout-gesture-start") == 0)
	{
		*outKind = VEIL_BUS_LAYOUT_GESTURE_START;
		return true;
	}
	if (strcmp(rawCmd, "layout-gesture-next") == 0)
	{
		*outKind = VEIL_BUS_LAYOUT_GESTURE_NEXT;
		return true;
	}
	if (strcmp(rawCmd, "layout-gesture-end") == 0)
	{
		*outKind = VEIL_BUS_LAYOUT_GESTURE_END;
		return true;
	}
	return false;
}

bool veilEventBusPublish(VeilBusEventKind kind)
{
	const char *cmd = veilEventBusCommandName(kind);
	if (cmd[0] == '\0')
	{
		return false;
	}
	return veilIpcSend(cmd);
}

void veilLayoutGestureInit(VeilLayoutGestureBus *bus, double holdDelaySec)
{
	if (bus == NULL)
	{
		return;
	}
	memset(bus, 0, sizeof(*bus));
	bus->holdDelaySec = holdDelaySec > 0.0 ? holdDelaySec : 0.22;
}

void veilLayoutGestureBegin(VeilLayoutGestureBus *bus, double nowSec)
{
	if (bus == NULL)
	{
		return;
	}
	bus->active = true;
	bus->shown = false;
	bus->startSec = nowSec;
}

bool veilLayoutGestureNext(VeilLayoutGestureBus *bus)
{
	if (bus == NULL || !bus->active)
	{
		return false;
	}
	if (!bus->shown)
	{
		bus->shown = true;
		if (!emitBusEvent(bus, VEIL_BUS_LAYOUT_GESTURE_START))
		{
			return false;
		}
	}
	return emitBusEvent(bus, VEIL_BUS_LAYOUT_GESTURE_NEXT);
}

bool veilLayoutGestureTick(VeilLayoutGestureBus *bus, double nowSec)
{
	if (bus == NULL || !bus->active || bus->shown)
	{
		return false;
	}
	if ((nowSec - bus->startSec) < bus->holdDelaySec)
	{
		return false;
	}
	bus->shown = true;
	return emitBusEvent(bus, VEIL_BUS_LAYOUT_GESTURE_START);
}

bool veilLayoutGestureEnd(VeilLayoutGestureBus *bus)
{
	if (bus == NULL || !bus->active)
	{
		return false;
	}
	bool wasShown = bus->shown;
	bus->active = false;
	bus->shown = false;
	return emitBusEvent(bus, wasShown ? VEIL_BUS_LAYOUT_GESTURE_END : VEIL_BUS_LAYOUT_TOGGLE);
}

bool veilLayoutGestureCancel(VeilLayoutGestureBus *bus)
{
	if (bus == NULL || !bus->active)
	{
		return false;
	}
	bool wasShown = bus->shown;
	bus->active = false;
	bus->shown = false;
	if (!wasShown)
	{
		return true;
	}
	return emitBusEvent(bus, VEIL_BUS_LAYOUT_GESTURE_END);
}
