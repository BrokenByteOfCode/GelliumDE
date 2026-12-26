#ifndef HANDLER_SESSION_H
#define HANDLER_SESSION_H

#include "core/handlerPayload.h"
#include "core/handlerPhysics.h"

#include <stdbool.h>

typedef enum
{
	HANDLER_PHASE_IDLE = 0,
	HANDLER_PHASE_ARMED,
	HANDLER_PHASE_DRAGGING,
	HANDLER_PHASE_RETURNING
} HandlerDragPhase;

typedef struct
{
	int id;
	double x;
	double y;
	double w;
	double h;
	unsigned int acceptedKinds;
	HandlerDropAction defaultAction;
	bool enabled;
	void *userData;
} HandlerDropZone;

typedef struct
{
	HandlerDragPhase phase;
	double originLocalX;
	double originLocalY;
	double originRootX;
	double originRootY;
	double currentLocalX;
	double currentLocalY;
	double currentRootX;
	double currentRootY;
	double dragThresholdPx;
	HandlerDragPhysics physics;
	HandlerPayload payload;
	HandlerDropAction activeAction;
	int hoveredZoneId;
	bool externalTargetHover;
	bool externalTargetAccepted;
	HandlerDropAction externalTargetAction;
	double returnElapsedSec;
} HandlerSession;

void handlerSessionInit(HandlerSession *session);
void handlerSessionDestroy(HandlerSession *session);
bool handlerSessionArm(
	HandlerSession *session,
	double localX,
	double localY,
	double rootX,
	double rootY,
	const HandlerPayload *payload
);
bool handlerSessionUpdatePointer(
	HandlerSession *session,
	double localX,
	double localY,
	double rootX,
	double rootY,
	bool shiftHeld,
	bool ctrlHeld,
	bool altHeld,
	const HandlerDropZone *zones,
	int zoneCount,
	bool *outJustStarted
);
bool handlerSessionStep(HandlerSession *session, double dtSec, bool reducedMotion);
HandlerDropAction handlerSessionFinish(
	HandlerSession *session,
	bool acceptDrop,
	bool reducedMotion,
	int *outZoneId
);
void handlerSessionCancel(HandlerSession *session, bool reducedMotion);

#endif
