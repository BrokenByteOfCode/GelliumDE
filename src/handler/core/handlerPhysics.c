#include "core/handlerPhysics.h"
#include "utils/veilAnim.h"

#include <math.h>

static const double MAX_DT_SEC = 0.033;
static const double SUBSTEP_THRESHOLD_SEC = 0.016;
static const double POS_STIFFNESS = 520.0;
static const double POS_DAMPING = 38.0;
static const double ANG_STIFFNESS = 220.0;
static const double ANG_DAMPING = 14.0;
static const double MAX_TILT_DEG = 20.0;

HandlerDragPhysics handlerPhysicsCreate(double x, double y)
{
	HandlerDragPhysics state;
	state.x = x;
	state.y = y;
	state.vx = 0.0;
	state.vy = 0.0;
	state.angleDeg = 0.0;
	state.angularVel = 0.0;
	state.targetX = x;
	state.targetY = y;
	return state;
}

static HandlerDragPhysics integrateSubstep(
	HandlerDragPhysics state,
	double targetX,
	double targetY,
	double dt
)
{
	double dx = targetX - state.x;
	double dy = targetY - state.y;
	double ax = dx * POS_STIFFNESS - state.vx * POS_DAMPING;
	double ay = dy * POS_STIFFNESS - state.vy * POS_DAMPING;

	double vx = state.vx + ax * dt;
	double vy = state.vy + ay * dt;
	double x = state.x + vx * dt;
	double y = state.y + vy * dt;

	double driveDeg = veilClamp(dx * 0.24 + vx * 0.012, -18.0, 18.0);
	double angularAcc = (driveDeg - state.angleDeg) * ANG_STIFFNESS - state.angularVel * ANG_DAMPING;
	double angularVel = state.angularVel + angularAcc * dt;
	double angleDeg = veilClamp(state.angleDeg + angularVel * dt, -MAX_TILT_DEG, MAX_TILT_DEG);

	HandlerDragPhysics next;
	next.x = x;
	next.y = y;
	next.vx = vx;
	next.vy = vy;
	next.angleDeg = angleDeg;
	next.angularVel = angularVel;
	next.targetX = targetX;
	next.targetY = targetY;
	return next;
}

HandlerDragPhysics handlerPhysicsStep(
	HandlerDragPhysics state,
	double targetX,
	double targetY,
	double dtSec,
	bool reducedMotion
)
{
	if (reducedMotion)
	{
		return handlerPhysicsCreate(targetX, targetY);
	}

	double clampedDt = veilClamp(dtSec, 0.001, MAX_DT_SEC);
	if (clampedDt > SUBSTEP_THRESHOLD_SEC)
	{
		double halfDt = clampedDt * 0.5;
		HandlerDragPhysics mid = integrateSubstep(state, targetX, targetY, halfDt);
		return integrateSubstep(mid, targetX, targetY, halfDt);
	}

	return integrateSubstep(state, targetX, targetY, clampedDt);
}

bool handlerPhysicsIsSettled(HandlerDragPhysics state)
{
	return fabs(state.targetX - state.x) < 0.25
		&& fabs(state.targetY - state.y) < 0.25
		&& fabs(state.vx) < 1.0
		&& fabs(state.vy) < 1.0
		&& fabs(state.angleDeg) < 0.1
		&& fabs(state.angularVel) < 0.5;
}
