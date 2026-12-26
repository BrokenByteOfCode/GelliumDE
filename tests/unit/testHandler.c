#include "core/handlerPayload.h"
#include "core/handlerPhysics.h"
#include "core/handlerSession.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool nearEq(double a, double b, double eps)
{
	return fabs(a - b) <= eps;
}

static void testPhysicsCreateAndSingleStep(void)
{
	HandlerDragPhysics s = handlerPhysicsCreate(10.0, 20.0);
	assert(s.x == 10.0 && s.y == 20.0);
	assert(s.vx == 0.0 && s.vy == 0.0);
	assert(s.angleDeg == 0.0 && s.angularVel == 0.0);
	assert(s.targetX == 10.0 && s.targetY == 20.0);
	assert(handlerPhysicsIsSettled(s));

	HandlerDragPhysics next = handlerPhysicsStep(s, 110.0, 20.0, 0.010, false);
	double dx = 100.0;
	double ax = dx * 520.0;
	double vx = ax * 0.010;
	double x = 10.0 + vx * 0.010;
	double driveDeg = dx * 0.24 + vx * 0.012;
	if (driveDeg > 18.0)
	{
		driveDeg = 18.0;
	}
	double angAcc = driveDeg * 220.0;
	double angVel = angAcc * 0.010;
	double ang = angVel * 0.010;
	if (ang > 20.0)
	{
		ang = 20.0;
	}

	assert(nearEq(next.vx, vx, 1e-9));
	assert(nearEq(next.x, x, 1e-9));
	assert(nearEq(next.y, 20.0, 1e-9));
	assert(nearEq(next.angularVel, angVel, 1e-9));
	assert(nearEq(next.angleDeg, ang, 1e-9));
	assert(!handlerPhysicsIsSettled(next));
}

static void testPhysicsSubstepAndClamping(void)
{
	HandlerDragPhysics start = handlerPhysicsCreate(0.0, 0.0);
	HandlerDragPhysics sub = handlerPhysicsStep(start, 100.0, 50.0, 0.024, false);
	HandlerDragPhysics mid = handlerPhysicsStep(start, 100.0, 50.0, 0.012, false);
	HandlerDragPhysics manual = handlerPhysicsStep(mid, 100.0, 50.0, 0.012, false);
	assert(nearEq(sub.x, manual.x, 1e-9));
	assert(nearEq(sub.y, manual.y, 1e-9));
	assert(nearEq(sub.angleDeg, manual.angleDeg, 1e-9));

	HandlerDragPhysics bigDt = handlerPhysicsStep(start, 100.0, 0.0, 1.0, false);
	HandlerDragPhysics maxDt = handlerPhysicsStep(start, 100.0, 0.0, 0.033, false);
	assert(nearEq(bigDt.x, maxDt.x, 1e-9));
	assert(nearEq(bigDt.angleDeg, maxDt.angleDeg, 1e-9));

	HandlerDragPhysics tinyDt = handlerPhysicsStep(start, 100.0, 0.0, 0.0001, false);
	HandlerDragPhysics minDt = handlerPhysicsStep(start, 100.0, 0.0, 0.001, false);
	assert(nearEq(tinyDt.x, minDt.x, 1e-9));

	HandlerDragPhysics huge = handlerPhysicsStep(start, 5000.0, 0.0, 0.016, false);
	assert(huge.angleDeg <= 20.0 && huge.angleDeg >= -20.0);

	HandlerDragPhysics snapped = handlerPhysicsStep(start, 240.0, 180.0, 0.016, true);
	assert(snapped.x == 240.0 && snapped.y == 180.0);
	assert(snapped.vx == 0.0 && snapped.vy == 0.0);
	assert(snapped.angleDeg == 0.0 && snapped.angularVel == 0.0);
	assert(handlerPhysicsIsSettled(snapped));
}

static void testPhysicsConvergence(void)
{
	HandlerDragPhysics s = handlerPhysicsCreate(0.0, 0.0);
	for (int i = 0; i < 300; i++)
	{
		s = handlerPhysicsStep(s, 300.0, -150.0, 0.016, false);
	}
	assert(handlerPhysicsIsSettled(s));
	assert(nearEq(s.x, 300.0, 0.25));
	assert(nearEq(s.y, -150.0, 0.25));
	assert(fabs(s.angleDeg) < 0.1);
}

static void testPayloadAndUriList(void)
{
	const char *paths[3] = {
		"/home/user/My File #1.txt",
		"/tmp/100% ready.pdf",
		"/home/user/folder/plain"
	};
	char *encoded = NULL;
	size_t encLen = 0;
	assert(handlerUriListEncode(paths, 3, &encoded, &encLen));
	assert(encoded != NULL && encLen > 0);

	char **decoded = NULL;
	int decCount = 0;
	assert(handlerUriListDecode(encoded, encLen, &decoded, &decCount));
	assert(decCount == 3);
	for (int i = 0; i < 3; i++)
	{
		assert(strcmp(decoded[i], paths[i]) == 0);
	}
	handlerUriListFree(decoded, decCount);
	free(encoded);

	const char *raw = "# comment\r\n\r\nfile://localhost/tmp/a%20b.txt\nfile:///tmp/bad%0Afile\n";
	assert(handlerUriListDecode(raw, strlen(raw), &decoded, &decCount));
	assert(decCount == 1);
	assert(strcmp(decoded[0], "/tmp/a b.txt") == 0);
	handlerUriListFree(decoded, decCount);

	HandlerPayload p;
	handlerPayloadInit(&p);
	assert(handlerPayloadSetFiles(&p, paths, 3, false, HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE, HANDLER_ACTION_MOVE));
	char summary[128];
	handlerPayloadFormatSummary(&p, summary, sizeof(summary));
	assert(strcmp(summary, "My File #1.txt (+2)") == 0);

	HandlerPayload copy;
	handlerPayloadInit(&copy);
	assert(handlerPayloadClone(&p, &copy));
	assert(copy.pathCount == 3);
	assert(strcmp(copy.paths[1], paths[1]) == 0);
	handlerPayloadDestroy(&copy);

	assert(handlerPayloadSetText(&p, "hello\nworld", 11));
	assert(p.kind == HANDLER_PAYLOAD_TEXT);
	assert(strcmp(p.label, "hello world") == 0);

	assert(handlerPayloadSetApp(&p, "gellium-settings", "Settings"));
	assert(p.kind == HANDLER_PAYLOAD_APP);
	assert(strcmp(p.label, "Settings") == 0);

	handlerPayloadDestroy(&p);
}

static void testSessionLifecycle(void)
{
	HandlerSession sess;
	handlerSessionInit(&sess);

	const char *paths[1] = { "/tmp/item.txt" };
	HandlerPayload p;
	handlerPayloadInit(&p);
	assert(handlerPayloadSetFiles(&p, paths, 1, false, HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE | HANDLER_ACTION_LINK, HANDLER_ACTION_MOVE));
	assert(handlerSessionArm(&sess, 10.0, 10.0, 110.0, 110.0, &p));
	handlerPayloadDestroy(&p);
	assert(sess.phase == HANDLER_PHASE_ARMED);

	HandlerDropZone zones[1] = {
		{ 42, 50.0, 50.0, 100.0, 40.0, HANDLER_PAYLOAD_FILES, HANDLER_ACTION_MOVE, true, NULL }
	};
	bool started = false;
	assert(!handlerSessionUpdatePointer(&sess, 12.0, 12.0, 112.0, 112.0, false, false, false, zones, 1, &started));
	assert(!started && sess.phase == HANDLER_PHASE_ARMED);

	assert(handlerSessionUpdatePointer(&sess, 80.0, 60.0, 180.0, 160.0, false, true, false, zones, 1, &started));
	assert(started && sess.phase == HANDLER_PHASE_DRAGGING);
	assert(sess.hoveredZoneId == 42);
	assert(sess.activeAction == HANDLER_ACTION_COPY);

	int zoneId = -1;
	HandlerDropAction act = handlerSessionFinish(&sess, true, false, &zoneId);
	assert(act == HANDLER_ACTION_COPY);
	assert(zoneId == 42);
	assert(sess.phase == HANDLER_PHASE_IDLE);

	assert(handlerPayloadSetText(&p, "note", 4));
	assert(handlerSessionArm(&sess, 0.0, 0.0, 10.0, 10.0, &p));
	handlerPayloadDestroy(&p);
	assert(handlerSessionUpdatePointer(&sess, 40.0, 0.0, 50.0, 10.0, false, false, false, zones, 1, &started));
	assert(sess.hoveredZoneId == -1);
	handlerSessionCancel(&sess, false);
	assert(sess.phase == HANDLER_PHASE_RETURNING);
	for (int i = 0; i < 300 && sess.phase == HANDLER_PHASE_RETURNING; i++)
	{
		handlerSessionStep(&sess, 0.016, false);
	}
	assert(sess.phase == HANDLER_PHASE_IDLE);

	handlerSessionDestroy(&sess);
}

int main(void)
{
	testPhysicsCreateAndSingleStep();
	testPhysicsSubstepAndClamping();
	testPhysicsConvergence();
	testPayloadAndUriList();
	testSessionLifecycle();
	printf("test_handler: all checks passed\n");
	return 0;
}
