#include "core/handlerSession.h"

#include <math.h>
#include <string.h>

static HandlerDropAction resolveAction(
	const HandlerPayload *payload,
	const HandlerDropZone *zone,
	bool shiftHeld,
	bool ctrlHeld,
	bool altHeld
)
{
	unsigned int allowed = payload->allowedActions;
	if (allowed == 0)
	{
		return HANDLER_ACTION_NONE;
	}
	if (ctrlHeld && (allowed & HANDLER_ACTION_COPY))
	{
		return HANDLER_ACTION_COPY;
	}
	if (shiftHeld && (allowed & HANDLER_ACTION_MOVE))
	{
		return HANDLER_ACTION_MOVE;
	}
	if (altHeld && (allowed & HANDLER_ACTION_LINK))
	{
		return HANDLER_ACTION_LINK;
	}
	if (zone != NULL && zone->defaultAction != HANDLER_ACTION_NONE && (allowed & zone->defaultAction))
	{
		return zone->defaultAction;
	}
	if (payload->defaultAction != HANDLER_ACTION_NONE && (allowed & payload->defaultAction))
	{
		return payload->defaultAction;
	}
	if (allowed & HANDLER_ACTION_MOVE)
	{
		return HANDLER_ACTION_MOVE;
	}
	if (allowed & HANDLER_ACTION_COPY)
	{
		return HANDLER_ACTION_COPY;
	}
	if (allowed & HANDLER_ACTION_LINK)
	{
		return HANDLER_ACTION_LINK;
	}
	return HANDLER_ACTION_NONE;
}

static void resetSessionToIdle(HandlerSession *session)
{
	double threshold = session->dragThresholdPx > 0.0 ? session->dragThresholdPx : 6.0;
	handlerPayloadDestroy(&session->payload);
	memset(session, 0, sizeof(*session));
	session->phase = HANDLER_PHASE_IDLE;
	session->dragThresholdPx = threshold;
	session->hoveredZoneId = -1;
}

void handlerSessionInit(HandlerSession *session)
{
	if (session == NULL)
	{
		return;
	}
	memset(session, 0, sizeof(*session));
	session->phase = HANDLER_PHASE_IDLE;
	session->dragThresholdPx = 6.0;
	session->hoveredZoneId = -1;
}

void handlerSessionDestroy(HandlerSession *session)
{
	if (session == NULL)
	{
		return;
	}
	handlerPayloadDestroy(&session->payload);
	memset(session, 0, sizeof(*session));
	session->hoveredZoneId = -1;
}

bool handlerSessionArm(
	HandlerSession *session,
	double localX,
	double localY,
	double rootX,
	double rootY,
	const HandlerPayload *payload
)
{
	if (session == NULL || payload == NULL || payload->kind == HANDLER_PAYLOAD_NONE)
	{
		return false;
	}
	resetSessionToIdle(session);
	if (!handlerPayloadClone(payload, &session->payload))
	{
		return false;
	}
	session->phase = HANDLER_PHASE_ARMED;
	session->originLocalX = localX;
	session->originLocalY = localY;
	session->originRootX = rootX;
	session->originRootY = rootY;
	session->currentLocalX = localX;
	session->currentLocalY = localY;
	session->currentRootX = rootX;
	session->currentRootY = rootY;
	session->physics = handlerPhysicsCreate(rootX, rootY);
	session->activeAction = resolveAction(&session->payload, NULL, false, false, false);
	session->hoveredZoneId = -1;
	return true;
}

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
)
{
	if (outJustStarted != NULL)
	{
		*outJustStarted = false;
	}
	if (session == NULL)
	{
		return false;
	}
	if (session->phase != HANDLER_PHASE_ARMED && session->phase != HANDLER_PHASE_DRAGGING)
	{
		return false;
	}

	session->currentLocalX = localX;
	session->currentLocalY = localY;
	session->currentRootX = rootX;
	session->currentRootY = rootY;

	if (session->phase == HANDLER_PHASE_ARMED)
	{
		double dist = hypot(localX - session->originLocalX, localY - session->originLocalY);
		if (dist < session->dragThresholdPx)
		{
			return false;
		}
		session->phase = HANDLER_PHASE_DRAGGING;
		session->physics = handlerPhysicsCreate(rootX, rootY);
		if (outJustStarted != NULL)
		{
			*outJustStarted = true;
		}
	}

	const HandlerDropZone *hitZone = NULL;
	if (zones != NULL && zoneCount > 0)
	{
		for (int i = 0; i < zoneCount; i++)
		{
			const HandlerDropZone *z = &zones[i];
			if (!z->enabled || z->w <= 0.0 || z->h <= 0.0)
			{
				continue;
			}
			if ((z->acceptedKinds & session->payload.kind) == 0)
			{
				continue;
			}
			if (localX >= z->x && localX <= z->x + z->w && localY >= z->y && localY <= z->y + z->h)
			{
				hitZone = z;
				break;
			}
		}
	}

	session->hoveredZoneId = hitZone != NULL ? hitZone->id : -1;
	session->activeAction = resolveAction(&session->payload, hitZone, shiftHeld, ctrlHeld, altHeld);
	return true;
}

bool handlerSessionStep(HandlerSession *session, double dtSec, bool reducedMotion)
{
	if (session == NULL)
	{
		return false;
	}
	if (session->phase == HANDLER_PHASE_DRAGGING)
	{
		session->physics = handlerPhysicsStep(
			session->physics,
			session->currentRootX,
			session->currentRootY,
			dtSec,
			reducedMotion
		);
		return true;
	}
	if (session->phase == HANDLER_PHASE_RETURNING)
	{
		session->returnElapsedSec += dtSec;
		session->physics = handlerPhysicsStep(
			session->physics,
			session->originRootX,
			session->originRootY,
			dtSec,
			reducedMotion
		);
		session->physics = handlerPhysicsStep(
			session->physics,
			session->originRootX,
			session->originRootY,
			dtSec,
			reducedMotion
		);
		if (reducedMotion || handlerPhysicsIsSettled(session->physics) || session->returnElapsedSec >= 0.18)
		{
			resetSessionToIdle(session);
			return false;
		}
		return true;
	}
	return false;
}

HandlerDropAction handlerSessionFinish(
	HandlerSession *session,
	bool acceptDrop,
	bool reducedMotion,
	int *outZoneId
)
{
	if (outZoneId != NULL)
	{
		*outZoneId = -1;
	}
	if (session == NULL)
	{
		return HANDLER_ACTION_NONE;
	}
	if (session->phase == HANDLER_PHASE_ARMED)
	{
		resetSessionToIdle(session);
		return HANDLER_ACTION_NONE;
	}
	if (session->phase != HANDLER_PHASE_DRAGGING)
	{
		return HANDLER_ACTION_NONE;
	}

	if (acceptDrop && session->hoveredZoneId >= 0)
	{
		HandlerDropAction action = session->activeAction;
		if (outZoneId != NULL)
		{
			*outZoneId = session->hoveredZoneId;
		}
		resetSessionToIdle(session);
		return action;
	}

	if (reducedMotion)
	{
		resetSessionToIdle(session);
		return HANDLER_ACTION_NONE;
	}

	session->phase = HANDLER_PHASE_RETURNING;
	session->returnElapsedSec = 0.0;
	session->hoveredZoneId = -1;
	session->externalTargetHover = false;
	session->externalTargetAccepted = false;
	session->physics.targetX = session->originRootX;
	session->physics.targetY = session->originRootY;
	return HANDLER_ACTION_NONE;
}

void handlerSessionCancel(HandlerSession *session, bool reducedMotion)
{
	if (session == NULL)
	{
		return;
	}
	if (session->phase == HANDLER_PHASE_IDLE)
	{
		return;
	}
	if (session->phase == HANDLER_PHASE_ARMED || reducedMotion)
	{
		resetSessionToIdle(session);
		return;
	}
	session->phase = HANDLER_PHASE_RETURNING;
	session->returnElapsedSec = 0.0;
	session->hoveredZoneId = -1;
	session->externalTargetHover = false;
	session->externalTargetAccepted = false;
	session->physics.targetX = session->originRootX;
	session->physics.targetY = session->originRootY;
}
