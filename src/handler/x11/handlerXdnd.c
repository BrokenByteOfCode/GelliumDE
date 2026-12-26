#include "x11/handlerXdnd.h"

#include <X11/Xatom.h>
#include <stdlib.h>
#include <string.h>

static const long XDND_VERSION = 5;

static Atom actionToAtom(const HandlerXdndAtoms *a, HandlerDropAction action)
{
	if (action == HANDLER_ACTION_COPY)
	{
		return a->xdndActionCopy;
	}
	if (action == HANDLER_ACTION_LINK)
	{
		return a->xdndActionLink;
	}
	return a->xdndActionMove;
}

static HandlerDropAction atomToAction(const HandlerXdndAtoms *a, Atom atom)
{
	if (atom == a->xdndActionCopy)
	{
		return HANDLER_ACTION_COPY;
	}
	if (atom == a->xdndActionLink)
	{
		return HANDLER_ACTION_LINK;
	}
	if (atom == a->xdndActionMove)
	{
		return HANDLER_ACTION_MOVE;
	}
	return HANDLER_ACTION_COPY;
}

static void sendClientMessage(
	Display *dpy,
	Window target,
	Atom type,
	long l0,
	long l1,
	long l2,
	long l3,
	long l4
)
{
	XClientMessageEvent msg;
	memset(&msg, 0, sizeof(msg));
	msg.type = ClientMessage;
	msg.display = dpy;
	msg.window = target;
	msg.message_type = type;
	msg.format = 32;
	msg.data.l[0] = l0;
	msg.data.l[1] = l1;
	msg.data.l[2] = l2;
	msg.data.l[3] = l3;
	msg.data.l[4] = l4;
	XSendEvent(dpy, target, False, NoEventMask, (XEvent *)&msg);
	XFlush(dpy);
}

static Window queryWindowProp(Display *dpy, Window win, Atom prop)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nItems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	Window result = None;
	if (XGetWindowProperty(dpy, win, prop, 0, 1, False, XA_WINDOW, &actualType, &actualFormat, &nItems, &bytesAfter, &data) == Success)
	{
		if (actualType == XA_WINDOW && actualFormat == 32 && nItems >= 1 && data != NULL)
		{
			result = *(Window *)data;
		}
		if (data != NULL)
		{
			XFree(data);
		}
	}
	return result;
}

static bool queryXdndAware(Display *dpy, Atom xdndAwareAtom, Window win)
{
	Atom actualType = None;
	int actualFormat = 0;
	unsigned long nItems = 0;
	unsigned long bytesAfter = 0;
	unsigned char *data = NULL;
	bool aware = false;
	if (XGetWindowProperty(dpy, win, xdndAwareAtom, 0, 1, False, XA_ATOM, &actualType, &actualFormat, &nItems, &bytesAfter, &data) == Success)
	{
		if (actualFormat == 32 && nItems >= 1 && data != NULL)
		{
			long ver = (long)(*(Atom *)data);
			aware = (ver >= 3);
		}
		if (data != NULL)
		{
			XFree(data);
		}
	}
	return aware;
}

static Window findTargetWindow(const HandlerXdnd *xdnd, int rootX, int rootY, Window *outProxy)
{
	Window root = DefaultRootWindow(xdnd->dpy);
	Window cur = root;
	int tx = rootX;
	int ty = rootY;
	*outProxy = None;

	for (int depth = 0; depth < 16; depth++)
	{
		Window child = None;
		int cx = 0;
		int cy = 0;
		if (!XTranslateCoordinates(xdnd->dpy, cur, cur, tx, ty, &cx, &cy, &child))
		{
			break;
		}
		if (child == None || child == xdnd->ignoreWin)
		{
			break;
		}
		if (child == xdnd->selfWin)
		{
			return None;
		}
		if (queryXdndAware(xdnd->dpy, xdnd->atoms.xdndAware, child))
		{
			Window proxy = queryWindowProp(xdnd->dpy, child, xdnd->atoms.xdndProxy);
			if (proxy != None && queryWindowProp(xdnd->dpy, proxy, xdnd->atoms.xdndProxy) == proxy)
			{
				*outProxy = proxy;
			}
			else
			{
				*outProxy = child;
			}
			return child;
		}
		Window nextChild = child;
		Window unused = None;
		int nx = 0;
		int ny = 0;
		if (!XTranslateCoordinates(xdnd->dpy, cur, nextChild, tx, ty, &nx, &ny, &unused))
		{
			break;
		}
		tx = nx;
		ty = ny;
		cur = nextChild;
	}
	return None;
}

void handlerXdndInit(HandlerXdnd *xdnd, Display *dpy, Window selfWin)
{
	if (xdnd == NULL || dpy == NULL)
	{
		return;
	}
	memset(xdnd, 0, sizeof(*xdnd));
	xdnd->dpy = dpy;
	xdnd->selfWin = selfWin;
	xdnd->ignoreWin = None;
	xdnd->targetWin = None;
	xdnd->targetProxy = None;
	xdnd->incomingSource = None;
	xdnd->incomingType = None;

	xdnd->atoms.xdndAware = XInternAtom(dpy, "XdndAware", False);
	xdnd->atoms.xdndProxy = XInternAtom(dpy, "XdndProxy", False);
	xdnd->atoms.xdndSelection = XInternAtom(dpy, "XdndSelection", False);
	xdnd->atoms.xdndEnter = XInternAtom(dpy, "XdndEnter", False);
	xdnd->atoms.xdndPosition = XInternAtom(dpy, "XdndPosition", False);
	xdnd->atoms.xdndStatus = XInternAtom(dpy, "XdndStatus", False);
	xdnd->atoms.xdndLeave = XInternAtom(dpy, "XdndLeave", False);
	xdnd->atoms.xdndDrop = XInternAtom(dpy, "XdndDrop", False);
	xdnd->atoms.xdndFinished = XInternAtom(dpy, "XdndFinished", False);
	xdnd->atoms.xdndTypeList = XInternAtom(dpy, "XdndTypeList", False);
	xdnd->atoms.xdndActionCopy = XInternAtom(dpy, "XdndActionCopy", False);
	xdnd->atoms.xdndActionMove = XInternAtom(dpy, "XdndActionMove", False);
	xdnd->atoms.xdndActionLink = XInternAtom(dpy, "XdndActionLink", False);
	xdnd->atoms.uriList = XInternAtom(dpy, "text/uri-list", False);
	xdnd->atoms.textPlain = XInternAtom(dpy, "text/plain", False);
	xdnd->atoms.utf8String = XInternAtom(dpy, "UTF8_STRING", False);
	xdnd->atoms.targets = XInternAtom(dpy, "TARGETS", False);
	xdnd->atoms.selectionProp = XInternAtom(dpy, "HANDLER_XDND_DATA", False);

	if (selfWin != None)
	{
		Atom ver = (Atom)XDND_VERSION;
		XChangeProperty(dpy, selfWin, xdnd->atoms.xdndAware, XA_ATOM, 32, PropModeReplace, (unsigned char *)&ver, 1);
	}
}

void handlerXdndDestroy(HandlerXdnd *xdnd)
{
	if (xdnd == NULL)
	{
		return;
	}
	handlerXdndCancelSource(xdnd);
	handlerPayloadDestroy(&xdnd->sourcePayload);
	memset(xdnd, 0, sizeof(*xdnd));
}

void handlerXdndSetIgnoreWindow(HandlerXdnd *xdnd, Window ignoreWin)
{
	if (xdnd != NULL)
	{
		xdnd->ignoreWin = ignoreWin;
	}
}

void handlerXdndBeginSource(HandlerXdnd *xdnd, const HandlerPayload *payload, Time evTime)
{
	if (xdnd == NULL || xdnd->dpy == NULL || payload == NULL)
	{
		return;
	}
	handlerPayloadDestroy(&xdnd->sourcePayload);
	if (!handlerPayloadClone(payload, &xdnd->sourcePayload))
	{
		return;
	}

	xdnd->sourceActive = true;
	xdnd->targetWin = None;
	xdnd->targetProxy = None;
	xdnd->targetAware = false;
	xdnd->targetAccepted = false;
	xdnd->targetAction = HANDLER_ACTION_NONE;
	xdnd->offeredCount = 0;

	if (payload->kind == HANDLER_PAYLOAD_FILES)
	{
		xdnd->offeredTypes[xdnd->offeredCount++] = xdnd->atoms.uriList;
		xdnd->offeredTypes[xdnd->offeredCount++] = xdnd->atoms.utf8String;
	}
	else if (payload->kind == HANDLER_PAYLOAD_TEXT)
	{
		xdnd->offeredTypes[xdnd->offeredCount++] = xdnd->atoms.utf8String;
		xdnd->offeredTypes[xdnd->offeredCount++] = xdnd->atoms.textPlain;
	}
	else
	{
		xdnd->offeredTypes[xdnd->offeredCount++] = xdnd->atoms.textPlain;
	}

	XSetSelectionOwner(xdnd->dpy, xdnd->atoms.xdndSelection, xdnd->selfWin, evTime);
}

void handlerXdndUpdateSource(
	HandlerXdnd *xdnd,
	int rootX,
	int rootY,
	HandlerDropAction action,
	Time evTime,
	bool *outAccepted,
	HandlerDropAction *outAction
)
{
	if (outAccepted != NULL)
	{
		*outAccepted = false;
	}
	if (outAction != NULL)
	{
		*outAction = HANDLER_ACTION_NONE;
	}
	if (xdnd == NULL || !xdnd->sourceActive)
	{
		return;
	}

	Window proxy = None;
	Window nextTarget = findTargetWindow(xdnd, rootX, rootY, &proxy);
	if (nextTarget != xdnd->targetWin)
	{
		if (xdnd->targetWin != None && xdnd->targetProxy != None)
		{
			sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndLeave, (long)xdnd->selfWin, 0, 0, 0, 0);
		}
		xdnd->targetWin = nextTarget;
		xdnd->targetProxy = proxy;
		xdnd->targetAware = (nextTarget != None && proxy != None);
		xdnd->targetAccepted = false;
		xdnd->targetAction = HANDLER_ACTION_NONE;
		if (xdnd->targetAware)
		{
			long flags = (XDND_VERSION << 24);
			long t0 = xdnd->offeredCount > 0 ? (long)xdnd->offeredTypes[0] : 0;
			long t1 = xdnd->offeredCount > 1 ? (long)xdnd->offeredTypes[1] : 0;
			long t2 = xdnd->offeredCount > 2 ? (long)xdnd->offeredTypes[2] : 0;
			sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndEnter, (long)xdnd->selfWin, flags, t0, t1, t2);
		}
	}

	if (xdnd->targetAware && xdnd->targetProxy != None)
	{
		long packedPos = ((long)(rootX & 0xFFFF) << 16) | (long)(rootY & 0xFFFF);
		Atom actAtom = actionToAtom(&xdnd->atoms, action);
		sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndPosition, (long)xdnd->selfWin, 0, packedPos, (long)evTime, (long)actAtom);
	}

	if (outAccepted != NULL)
	{
		*outAccepted = xdnd->targetAccepted;
	}
	if (outAction != NULL)
	{
		*outAction = xdnd->targetAction;
	}
}

bool handlerXdndDropSource(HandlerXdnd *xdnd, Time evTime)
{
	if (xdnd == NULL || !xdnd->sourceActive)
	{
		return false;
	}
	bool sent = false;
	if (xdnd->targetAware && xdnd->targetAccepted && xdnd->targetProxy != None)
	{
		sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndDrop, (long)xdnd->selfWin, 0, (long)evTime, 0, 0);
		sent = true;
	}
	else if (xdnd->targetAware && xdnd->targetProxy != None)
	{
		sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndLeave, (long)xdnd->selfWin, 0, 0, 0, 0);
	}
	xdnd->sourceActive = false;
	xdnd->targetWin = None;
	xdnd->targetProxy = None;
	xdnd->targetAware = false;
	xdnd->targetAccepted = false;
	xdnd->targetAction = HANDLER_ACTION_NONE;
	return sent;
}

void handlerXdndCancelSource(HandlerXdnd *xdnd)
{
	if (xdnd == NULL || !xdnd->sourceActive)
	{
		return;
	}
	if (xdnd->targetAware && xdnd->targetProxy != None)
	{
		sendClientMessage(xdnd->dpy, xdnd->targetProxy, xdnd->atoms.xdndLeave, (long)xdnd->selfWin, 0, 0, 0, 0);
	}
	xdnd->sourceActive = false;
	xdnd->targetWin = None;
	xdnd->targetProxy = None;
	xdnd->targetAware = false;
	xdnd->targetAccepted = false;
	xdnd->targetAction = HANDLER_ACTION_NONE;
}

static void handleSelectionRequest(HandlerXdnd *xdnd, const XSelectionRequestEvent *req)
{
	XSelectionEvent reply;
	memset(&reply, 0, sizeof(reply));
	reply.type = SelectionNotify;
	reply.display = req->display;
	reply.requestor = req->requestor;
	reply.selection = req->selection;
	reply.target = req->target;
	reply.property = None;
	reply.time = req->time;

	if (req->selection == xdnd->atoms.xdndSelection && xdnd->sourcePayload.kind != HANDLER_PAYLOAD_NONE)
	{
		Atom prop = req->property != None ? req->property : req->target;
		if (req->target == xdnd->atoms.targets)
		{
			XChangeProperty(req->display, req->requestor, prop, XA_ATOM, 32, PropModeReplace, (unsigned char *)xdnd->offeredTypes, xdnd->offeredCount);
			reply.property = prop;
		}
		else if (req->target == xdnd->atoms.uriList && xdnd->sourcePayload.kind == HANDLER_PAYLOAD_FILES)
		{
			char *encoded = NULL;
			size_t encLen = 0;
			if (handlerUriListEncode((const char *const *)xdnd->sourcePayload.paths, xdnd->sourcePayload.pathCount, &encoded, &encLen))
			{
				XChangeProperty(req->display, req->requestor, prop, xdnd->atoms.uriList, 8, PropModeReplace, (unsigned char *)encoded, (int)encLen);
				free(encoded);
				reply.property = prop;
			}
		}
		else if ((req->target == xdnd->atoms.utf8String || req->target == xdnd->atoms.textPlain) && xdnd->sourcePayload.data != NULL)
		{
			XChangeProperty(req->display, req->requestor, prop, req->target, 8, PropModeReplace, (unsigned char *)xdnd->sourcePayload.data, (int)xdnd->sourcePayload.dataLen);
			reply.property = prop;
		}
		else if ((req->target == xdnd->atoms.utf8String || req->target == xdnd->atoms.textPlain) && xdnd->sourcePayload.kind == HANDLER_PAYLOAD_FILES)
		{
			char *encoded = NULL;
			size_t encLen = 0;
			if (handlerUriListEncode((const char *const *)xdnd->sourcePayload.paths, xdnd->sourcePayload.pathCount, &encoded, &encLen))
			{
				XChangeProperty(req->display, req->requestor, prop, req->target, 8, PropModeReplace, (unsigned char *)encoded, (int)encLen);
				free(encoded);
				reply.property = prop;
			}
		}
	}

	XSendEvent(req->display, req->requestor, False, NoEventMask, (XEvent *)&reply);
}

static bool handleSelectionNotify(
	HandlerXdnd *xdnd,
	const XSelectionEvent *sev,
	const HandlerXdndCallbacks *cbs,
	void *userData
)
{
	if (sev->selection != xdnd->atoms.xdndSelection || !xdnd->incomingActive)
	{
		return false;
	}

	bool accepted = false;
	if (sev->property != None)
	{
		Atom actualType = None;
		int actualFormat = 0;
		unsigned long nItems = 0;
		unsigned long bytesAfter = 0;
		unsigned char *data = NULL;
		if (XGetWindowProperty(xdnd->dpy, xdnd->selfWin, sev->property, 0, 65536, True, AnyPropertyType, &actualType, &actualFormat, &nItems, &bytesAfter, &data) == Success && data != NULL)
		{
			HandlerPayload payload;
			handlerPayloadInit(&payload);
			if (xdnd->incomingType == xdnd->atoms.uriList)
			{
				char **paths = NULL;
				int count = 0;
				if (handlerUriListDecode((const char *)data, (size_t)nItems, &paths, &count))
				{
					handlerPayloadSetFiles(&payload, (const char *const *)paths, count, false, HANDLER_ACTION_COPY | HANDLER_ACTION_MOVE, xdnd->incomingAction);
					handlerUriListFree(paths, count);
				}
			}
			else
			{
				handlerPayloadSetText(&payload, (const char *)data, (size_t)nItems);
			}
			XFree(data);

			if (payload.kind != HANDLER_PAYLOAD_NONE && cbs != NULL && cbs->onTargetDrop != NULL)
			{
				accepted = cbs->onTargetDrop(userData, xdnd->incomingLocalX, xdnd->incomingLocalY, xdnd->incomingAction, &payload);
			}
			handlerPayloadDestroy(&payload);
		}
	}

	if (xdnd->incomingSource != None)
	{
		long flags = accepted ? 1L : 0L;
		Atom actAtom = accepted ? actionToAtom(&xdnd->atoms, xdnd->incomingAction) : None;
		sendClientMessage(xdnd->dpy, xdnd->incomingSource, xdnd->atoms.xdndFinished, (long)xdnd->selfWin, flags, (long)actAtom, 0, 0);
	}
	xdnd->incomingActive = false;
	xdnd->incomingSource = None;
	xdnd->incomingType = None;
	if (cbs != NULL && cbs->onTargetLeave != NULL)
	{
		cbs->onTargetLeave(userData);
	}
	return true;
}

bool handlerXdndHandleEvent(
	HandlerXdnd *xdnd,
	const XEvent *ev,
	const HandlerXdndCallbacks *cbs,
	void *userData
)
{
	if (xdnd == NULL || ev == NULL)
	{
		return false;
	}
	if (ev->type == SelectionRequest)
	{
		if (ev->xselectionrequest.selection == xdnd->atoms.xdndSelection)
		{
			handleSelectionRequest(xdnd, &ev->xselectionrequest);
			return true;
		}
		return false;
	}
	if (ev->type == SelectionNotify)
	{
		return handleSelectionNotify(xdnd, &ev->xselection, cbs, userData);
	}
	if (ev->type != ClientMessage)
	{
		return false;
	}

	const XClientMessageEvent *cm = &ev->xclient;
	Atom mt = cm->message_type;

	if (mt == xdnd->atoms.xdndStatus)
	{
		xdnd->targetAccepted = (cm->data.l[1] & 1L) != 0;
		xdnd->targetAction = xdnd->targetAccepted ? atomToAction(&xdnd->atoms, (Atom)cm->data.l[4]) : HANDLER_ACTION_NONE;
		return true;
	}
	if (mt == xdnd->atoms.xdndFinished)
	{
		handlerPayloadDestroy(&xdnd->sourcePayload);
		return true;
	}
	if (mt == xdnd->atoms.xdndEnter)
	{
		xdnd->incomingActive = true;
		xdnd->incomingSource = (Window)cm->data.l[0];
		xdnd->incomingType = None;
		bool hasTypeList = (cm->data.l[1] & 1L) != 0;
		if (hasTypeList && xdnd->incomingSource != None)
		{
			Atom typeListAtom = XInternAtom(xdnd->dpy, "XdndTypeList", False);
			Atom actualType = None;
			int actualFormat = 0;
			unsigned long nItems = 0;
			unsigned long bytesAfter = 0;
			unsigned char *data = NULL;
			if (XGetWindowProperty(xdnd->dpy, xdnd->incomingSource, typeListAtom, 0, 256, False, XA_ATOM, &actualType, &actualFormat, &nItems, &bytesAfter, &data) == Success && data != NULL && actualFormat == 32)
			{
				const Atom *atoms = (const Atom *)data;
				for (unsigned long i = 0; i < nItems; i++)
				{
					if (atoms[i] == xdnd->atoms.uriList)
					{
						xdnd->incomingType = atoms[i];
						break;
					}
					if ((atoms[i] == xdnd->atoms.utf8String || atoms[i] == xdnd->atoms.textPlain) && xdnd->incomingType == None)
					{
						xdnd->incomingType = atoms[i];
					}
				}
				XFree(data);
			}
		}
		if (xdnd->incomingType == None)
		{
			for (int i = 2; i <= 4; i++)
			{
				Atom t = (Atom)cm->data.l[i];
				if (t == xdnd->atoms.uriList)
				{
					xdnd->incomingType = t;
					break;
				}
				if ((t == xdnd->atoms.utf8String || t == xdnd->atoms.textPlain) && xdnd->incomingType == None)
				{
					xdnd->incomingType = t;
				}
			}
		}
		return true;
	}
	if (mt == xdnd->atoms.xdndPosition)
	{
		int rootX = (int)(int16_t)((cm->data.l[2] >> 16) & 0xFFFF);
		int rootY = (int)(int16_t)(cm->data.l[2] & 0xFFFF);
		Window child = None;
		int localX = 0;
		int localY = 0;
		XTranslateCoordinates(xdnd->dpy, DefaultRootWindow(xdnd->dpy), xdnd->selfWin, rootX, rootY, &localX, &localY, &child);
		xdnd->incomingLocalX = localX;
		xdnd->incomingLocalY = localY;
		HandlerDropAction reqAct = atomToAction(&xdnd->atoms, (Atom)cm->data.l[4]);
		HandlerPayloadKind kind = (xdnd->incomingType == xdnd->atoms.uriList) ? HANDLER_PAYLOAD_FILES : HANDLER_PAYLOAD_TEXT;
		HandlerDropAction acceptedAct = HANDLER_ACTION_NONE;
		if (xdnd->incomingType != None && cbs != NULL && cbs->onTargetHover != NULL)
		{
			acceptedAct = cbs->onTargetHover(userData, localX, localY, reqAct, kind);
		}
		xdnd->incomingAction = acceptedAct;
		long flags = (acceptedAct != HANDLER_ACTION_NONE) ? 1L : 0L;
		Atom actAtom = (acceptedAct != HANDLER_ACTION_NONE) ? actionToAtom(&xdnd->atoms, acceptedAct) : None;
		sendClientMessage(xdnd->dpy, (Window)cm->data.l[0], xdnd->atoms.xdndStatus, (long)xdnd->selfWin, flags, 0, 0, (long)actAtom);
		return true;
	}
	if (mt == xdnd->atoms.xdndLeave)
	{
		xdnd->incomingActive = false;
		xdnd->incomingSource = None;
		xdnd->incomingType = None;
		if (cbs != NULL && cbs->onTargetLeave != NULL)
		{
			cbs->onTargetLeave(userData);
		}
		return true;
	}
	if (mt == xdnd->atoms.xdndDrop)
	{
		if (xdnd->incomingActive && xdnd->incomingType != None && xdnd->incomingSource != None)
		{
			XConvertSelection(xdnd->dpy, xdnd->atoms.xdndSelection, xdnd->incomingType, xdnd->atoms.selectionProp, xdnd->selfWin, (Time)cm->data.l[2]);
		}
		else if (xdnd->incomingSource != None)
		{
			sendClientMessage(xdnd->dpy, xdnd->incomingSource, xdnd->atoms.xdndFinished, (long)xdnd->selfWin, 0, 0, 0, 0);
			xdnd->incomingActive = false;
		}
		return true;
	}
	return false;
}
