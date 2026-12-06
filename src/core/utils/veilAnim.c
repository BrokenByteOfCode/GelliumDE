#define _POSIX_C_SOURCE 200809L

#include "utils/veilAnim.h"

#include <math.h>
#include <time.h>

double veilAnimNowSec(void)
{
	struct timespec ts;
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

double veilAnimBoottimeSec(void)
{
	struct timespec ts;
#ifdef CLOCK_BOOTTIME
	if (clock_gettime(CLOCK_BOOTTIME, &ts) == 0)
	{
		return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
	}
#endif
	clock_gettime(CLOCK_MONOTONIC, &ts);
	return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

void veilSpringInit(VeilSpring *spring, double initial, double stiffness, double damping)
{
	spring->value = initial;
	spring->velocity = 0.0;
	spring->target = initial;
	spring->stiffness = stiffness;
	spring->damping = damping;
}

bool veilSpringStep(VeilSpring *spring, double dt, bool reducedMotion)
{
	if (reducedMotion)
	{
		bool changed = fabs(spring->value - spring->target) > 1e-4;
		spring->value = spring->target;
		spring->velocity = 0.0;
		return changed;
	}

	if (dt > 0.05)
	{
		dt = 0.05;
	}

	double displacement = spring->value - spring->target;
	double force = -spring->stiffness * displacement - spring->damping * spring->velocity;
	spring->velocity += force * dt;
	spring->value += spring->velocity * dt;

	if (fabs(spring->value - spring->target) < 0.001 && fabs(spring->velocity) < 0.002)
	{
		spring->value = spring->target;
		spring->velocity = 0.0;
		return false;
	}

	return true;
}

void veilScrollInit(VeilSmoothScroll *scroll, double duration)
{
	scroll->position = 0.0;
	scroll->startPosition = 0.0;
	scroll->target = 0.0;
	scroll->maxScroll = 0.0;
	scroll->duration = duration > 0.0 ? duration : 0.22;
	scroll->elapsed = 0.0;
	scroll->lastWheelSec = 0.0;
	scroll->wheelDir = 0;
	scroll->wheelStreak = 0;
}

void veilScrollReset(VeilSmoothScroll *scroll, double position)
{
	double clamped = veilClamp(position, 0.0, scroll->maxScroll);
	scroll->position = clamped;
	scroll->startPosition = clamped;
	scroll->target = clamped;
	scroll->elapsed = 0.0;
	scroll->wheelDir = 0;
	scroll->wheelStreak = 0;
}

void veilScrollSetBounds(VeilSmoothScroll *scroll, double maxScroll)
{
	scroll->maxScroll = maxScroll > 0.0 ? maxScroll : 0.0;
	scroll->target = veilClamp(scroll->target, 0.0, scroll->maxScroll);
	scroll->position = veilClamp(scroll->position, 0.0, scroll->maxScroll);
	scroll->startPosition = veilClamp(scroll->startPosition, 0.0, scroll->maxScroll);
}

bool veilScrollBy(VeilSmoothScroll *scroll, double delta)
{
	return veilScrollTo(scroll, scroll->target + delta);
}

bool veilScrollWheel(VeilSmoothScroll *scroll, int dir, double baseStep, double nowSec)
{
	if (dir == 0 || baseStep <= 0.0)
	{
		return false;
	}

	int sign = dir > 0 ? 1 : -1;
	if (sign == scroll->wheelDir && nowSec > 0.0 && (nowSec - scroll->lastWheelSec) < 0.14)
	{
		if (scroll->wheelStreak < 5)
		{
			scroll->wheelStreak++;
		}
	}
	else
	{
		scroll->wheelStreak = 0;
	}

	scroll->wheelDir = sign;
	scroll->lastWheelSec = nowSec;
	double mult = 1.0 + 0.25 * (double)scroll->wheelStreak;
	return veilScrollBy(scroll, (double)sign * baseStep * mult);
}

bool veilScrollTo(VeilSmoothScroll *scroll, double target)
{
	double clamped = veilClamp(target, 0.0, scroll->maxScroll);
	bool targetChanged = fabs(clamped - scroll->target) > 1e-6;
	if (targetChanged)
	{
		scroll->startPosition = scroll->position;
		scroll->target = clamped;
		scroll->elapsed = 0.0;
	}
	return targetChanged || fabs(scroll->position - clamped) > 0.1;
}

bool veilScrollEnsureVisible(VeilSmoothScroll *scroll, double itemTop, double itemBottom, double viewHeight)
{
	if (viewHeight <= 0.0)
	{
		return false;
	}

	double next = scroll->target;
	if (itemTop < next)
	{
		next = itemTop;
	}
	else if (itemBottom > next + viewHeight)
	{
		next = itemBottom - viewHeight;
	}

	return veilScrollTo(scroll, next);
}

bool veilScrollUpdate(VeilSmoothScroll *scroll, double dt, bool reducedMotion)
{
	if (reducedMotion)
	{
		bool changed = fabs(scroll->position - scroll->target) > 1e-6;
		scroll->position = scroll->target;
		scroll->startPosition = scroll->target;
		scroll->elapsed = scroll->duration;
		return changed;
	}

	double diff = scroll->target - scroll->position;
	if (fabs(diff) <= 0.1)
	{
		bool changed = fabs(diff) > 1e-6;
		scroll->position = scroll->target;
		scroll->startPosition = scroll->target;
		scroll->elapsed = scroll->duration;
		return changed;
	}

	double dur = scroll->duration > 0.0 ? scroll->duration : 0.22;
	double clampedDt = veilClamp(dt, 0.0, 0.05);
	scroll->elapsed += clampedDt;
	if (scroll->elapsed >= dur)
	{
		scroll->position = scroll->target;
		scroll->startPosition = scroll->target;
		scroll->elapsed = dur;
		return false;
	}

	double t = scroll->elapsed / dur;
	double ease = veilEaseOutCubic(t);
	scroll->position = veilLerp(scroll->startPosition, scroll->target, ease);
	return true;
}

double veilEaseOutCubic(double t)
{
	double c = veilClamp(t, 0.0, 1.0);
	double inv = 1.0 - c;
	return 1.0 - inv * inv * inv;
}

double veilClamp(double v, double lo, double hi)
{
	if (v < lo)
	{
		return lo;
	}

	if (v > hi)
	{
		return hi;
	}

	return v;
}

double veilLerp(double a, double b, double t)
{
	return a + (b - a) * t;
}
