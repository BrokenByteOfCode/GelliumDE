#ifndef SUDOFICY_INTERNAL_H
#define SUDOFICY_INTERNAL_H

#include "renderer/veilRenderer.h"
#include "services/x11/veilX11.h"
#include "state/veilStateFwd.h"
#include "ui/veilUi.h"
#include "utils/veilEventBus.h"
#include "utils/veilRootExec.h"

#include <X11/Xlib.h>
#include <pthread.h>
#include <stdbool.h>

#define SUDOFICY_CARD_W 440
#define SUDOFICY_CARD_H 244

typedef struct
{
	pthread_mutex_t mu;
	int refCount;
	bool done;
	VeilRootResult result;
	char err[192];
	char password[128];
	char **cmdArgv;
	int cmdArgc;
} SudoficyAuthJob;

typedef struct
{
	bool askpassMode;
	bool inputAnimDisabled;
	char reason[256];
	char userName[64];
	char cmdPreview[256];
	const char **cmdArgv;
	int cmdArgc;

	Window win;
	VeilRenderTarget *target;
	int winW;
	int winH;
	bool running;
	bool keyboardGrabbed;
	int exitCode;
	VeilInput pwInput;
	VeilLayoutGestureBus layoutGesture;
	KeyCode layoutTriggerCode;
	unsigned int layoutModMask;
	double busyPhase;
	double fadeProgress;
	bool fadeDone;
	Atom atomOpacity;
	int hoveredBtn;
	int focusTarget;
	double lastLayoutCheckSec;
	char errorMsg[192];
	bool busy;

	SudoficyAuthJob *activeJob;
} SudoficyApp;

void sudoficyWindowInit(VeilState *state, SudoficyApp *app);
void sudoficyWindowDestroy(VeilState *state, SudoficyApp *app);
void sudoficyRender(VeilState *state, SudoficyApp *app);
bool sudoficyUpdate(VeilState *state, SudoficyApp *app, double dt);
void sudoficyHandleEvent(VeilState *state, SudoficyApp *app, const XEvent *ev);

#endif
