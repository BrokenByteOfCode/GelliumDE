#ifndef VEIL_EVENT_BUS_H
#define VEIL_EVENT_BUS_H

#include <stdbool.h>

typedef enum
{
	VEIL_BUS_LAYOUT_TOGGLE = 0,
	VEIL_BUS_LAYOUT_GESTURE_START,
	VEIL_BUS_LAYOUT_GESTURE_NEXT,
	VEIL_BUS_LAYOUT_GESTURE_END
} VeilBusEventKind;

typedef bool (*VeilBusPublishFn)(VeilBusEventKind kind, void *userData);

typedef struct
{
	bool active;
	bool shown;
	double startSec;
	double holdDelaySec;
	VeilBusPublishFn publishFn;
	void *userData;
} VeilLayoutGestureBus;

const char *veilEventBusCommandName(VeilBusEventKind kind);
bool veilEventBusParse(const char *rawCmd, VeilBusEventKind *outKind);
bool veilEventBusPublish(VeilBusEventKind kind);

void veilLayoutGestureInit(VeilLayoutGestureBus *bus, double holdDelaySec);
void veilLayoutGestureBegin(VeilLayoutGestureBus *bus, double nowSec);
bool veilLayoutGestureNext(VeilLayoutGestureBus *bus);
bool veilLayoutGestureTick(VeilLayoutGestureBus *bus, double nowSec);
bool veilLayoutGestureEnd(VeilLayoutGestureBus *bus);
bool veilLayoutGestureCancel(VeilLayoutGestureBus *bus);

#endif
