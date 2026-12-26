#ifndef HANDLER_PHYSICS_H
#define HANDLER_PHYSICS_H

#include <stdbool.h>

typedef struct
{
	double x;
	double y;
	double vx;
	double vy;
	double angleDeg;
	double angularVel;
	double targetX;
	double targetY;
} HandlerDragPhysics;

HandlerDragPhysics handlerPhysicsCreate(double x, double y);
HandlerDragPhysics handlerPhysicsStep(
	HandlerDragPhysics state,
	double targetX,
	double targetY,
	double dtSec,
	bool reducedMotion
);
bool handlerPhysicsIsSettled(HandlerDragPhysics state);

#endif
