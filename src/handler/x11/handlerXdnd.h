#ifndef HANDLER_XDND_H
#define HANDLER_XDND_H

#include "core/handlerPayload.h"

#include <X11/Xlib.h>
#include <stdbool.h>

typedef struct
{
	Atom xdndAware;
	Atom xdndProxy;
	Atom xdndSelection;
	Atom xdndEnter;
	Atom xdndPosition;
	Atom xdndStatus;
	Atom xdndLeave;
	Atom xdndDrop;
	Atom xdndFinished;
	Atom xdndTypeList;
	Atom xdndActionCopy;
	Atom xdndActionMove;
	Atom xdndActionLink;
	Atom uriList;
	Atom textPlain;
	Atom utf8String;
	Atom targets;
	Atom selectionProp;
} HandlerXdndAtoms;

typedef struct
{
	HandlerDropAction (*onTargetHover)(
		void *userData,
		int localX,
		int localY,
		HandlerDropAction requestedAction,
		HandlerPayloadKind kind
	);
	void (*onTargetLeave)(void *userData);
	bool (*onTargetDrop)(
		void *userData,
		int localX,
		int localY,
		HandlerDropAction action,
		const HandlerPayload *payload
	);
} HandlerXdndCallbacks;

typedef struct
{
	Display *dpy;
	Window selfWin;
	Window ignoreWin;
	HandlerXdndAtoms atoms;

	bool sourceActive;
	Window targetWin;
	Window targetProxy;
	bool targetAware;
	bool targetAccepted;
	HandlerDropAction targetAction;
	Atom offeredTypes[4];
	int offeredCount;
	HandlerPayload sourcePayload;

	bool incomingActive;
	Window incomingSource;
	Atom incomingType;
	HandlerDropAction incomingAction;
	int incomingLocalX;
	int incomingLocalY;
} HandlerXdnd;

void handlerXdndInit(HandlerXdnd *xdnd, Display *dpy, Window selfWin);
void handlerXdndDestroy(HandlerXdnd *xdnd);
void handlerXdndSetIgnoreWindow(HandlerXdnd *xdnd, Window ignoreWin);
void handlerXdndBeginSource(HandlerXdnd *xdnd, const HandlerPayload *payload, Time evTime);
void handlerXdndUpdateSource(
	HandlerXdnd *xdnd,
	int rootX,
	int rootY,
	HandlerDropAction action,
	Time evTime,
	bool *outAccepted,
	HandlerDropAction *outAction
);
bool handlerXdndDropSource(HandlerXdnd *xdnd, Time evTime);
void handlerXdndCancelSource(HandlerXdnd *xdnd);
bool handlerXdndHandleEvent(
	HandlerXdnd *xdnd,
	const XEvent *ev,
	const HandlerXdndCallbacks *cbs,
	void *userData
);

#endif
