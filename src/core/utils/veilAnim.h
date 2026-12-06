#ifndef VEIL_ANIM_H
#define VEIL_ANIM_H

#include <stdbool.h>

typedef struct
{
	double value;
	double velocity;
	double target;
	double stiffness;
	double damping;
} VeilSpring;

typedef struct
{
	double position;
	double startPosition;
	double target;
	double maxScroll;
	double duration;
	double elapsed;
	double lastWheelSec;
	int wheelDir;
	int wheelStreak;
} VeilSmoothScroll;

double veilAnimNowSec(void);
double veilAnimBoottimeSec(void);
void veilSpringInit(VeilSpring *spring, double initial, double stiffness, double damping);
bool veilSpringStep(VeilSpring *spring, double dt, bool reducedMotion);
void veilScrollInit(VeilSmoothScroll *scroll, double duration);
void veilScrollReset(VeilSmoothScroll *scroll, double position);
void veilScrollSetBounds(VeilSmoothScroll *scroll, double maxScroll);
bool veilScrollBy(VeilSmoothScroll *scroll, double delta);
bool veilScrollWheel(VeilSmoothScroll *scroll, int dir, double baseStep, double nowSec);
bool veilScrollTo(VeilSmoothScroll *scroll, double target);
bool veilScrollEnsureVisible(VeilSmoothScroll *scroll, double itemTop, double itemBottom, double viewHeight);
bool veilScrollUpdate(VeilSmoothScroll *scroll, double dt, bool reducedMotion);
double veilEaseOutCubic(double t);
double veilClamp(double v, double lo, double hi);
double veilLerp(double a, double b, double t);

#endif
