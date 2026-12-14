#include "ui/x11/veilUiInputX11.h"

#include <X11/XKBlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>
#include <stdlib.h>
#include <string.h>

static XIM gInputIm = NULL;
static XIC gInputIc = NULL;
static Window gIcWindow = None;
static char gClipboardBuf[VEIL_INPUT_MAX];
static int gClipboardLen = 0;
static bool gClipboardOwned = false;
static Window gPendingPasteWin = None;
static Atom gAtomClipboard = None;
static Atom gAtomUtf8 = None;
static Atom gAtomTargets = None;
static Atom gAtomPasteProp = None;

static void ensureClipboardAtoms(Display *dpy)
{
	if (dpy == NULL || gAtomClipboard != None)
	{
		return;
	}

	gAtomClipboard = XInternAtom(dpy, "CLIPBOARD", False);
	gAtomUtf8 = XInternAtom(dpy, "UTF8_STRING", False);
	gAtomTargets = XInternAtom(dpy, "TARGETS", False);
	gAtomPasteProp = XInternAtom(dpy, "VEIL_CLIPBOARD_DATA", False);
}

static void ensureInputContext(Display *dpy, Window win)
{
	if (dpy == NULL || win == None)
	{
		return;
	}

	if (gInputIm == NULL)
	{
		XSetLocaleModifiers("");
		gInputIm = XOpenIM(dpy, NULL, NULL, NULL);
		if (gInputIm == NULL)
		{
			return;
		}
	}

	if (gInputIc == NULL || gIcWindow != win)
	{
		if (gInputIc != NULL)
		{
			XDestroyIC(gInputIc);
			gInputIc = NULL;
		}
		gInputIc = XCreateIC(
			gInputIm,
			XNInputStyle,
			XIMPreeditNothing | XIMStatusNothing,
			XNClientWindow,
			win,
			XNFocusWindow,
			win,
			NULL
		);
		gIcWindow = win;
	}
}

void veilInputX11ForgetWindow(Window win)
{
	if (win == None)
	{
		return;
	}

	if (gIcWindow == win)
	{
		if (gInputIc != NULL)
		{
			XDestroyIC(gInputIc);
			gInputIc = NULL;
		}
		gIcWindow = None;
	}
	if (gPendingPasteWin == win)
	{
		gPendingPasteWin = None;
	}
}

void veilInputX11Shutdown(void)
{
	if (gInputIc != NULL)
	{
		XDestroyIC(gInputIc);
		gInputIc = NULL;
	}
	if (gInputIm != NULL)
	{
		XCloseIM(gInputIm);
		gInputIm = NULL;
	}
	gIcWindow = None;
	gPendingPasteWin = None;
	gClipboardOwned = false;
	gClipboardLen = 0;
	gClipboardBuf[0] = '\0';
	gAtomClipboard = None;
	gAtomUtf8 = None;
	gAtomTargets = None;
	gAtomPasteProp = None;
}

unsigned int veilInputX11Modifiers(unsigned int xState)
{
	unsigned int mods = 0;
	if ((xState & ShiftMask) != 0)
	{
		mods |= VEIL_INPUT_MOD_SHIFT;
	}
	if ((xState & ControlMask) != 0)
	{
		mods |= VEIL_INPUT_MOD_CTRL;
	}
	if ((xState & Mod1Mask) != 0)
	{
		mods |= VEIL_INPUT_MOD_ALT;
	}
	return mods;
}

static VeilInputKey mapXKeySym(KeySym sym)
{
	switch (sym)
	{
		case XK_Left:
		case XK_KP_Left:
			return VEIL_INPUT_KEY_LEFT;
		case XK_Right:
		case XK_KP_Right:
			return VEIL_INPUT_KEY_RIGHT;
		case XK_Home:
		case XK_KP_Home:
			return VEIL_INPUT_KEY_HOME;
		case XK_End:
		case XK_KP_End:
			return VEIL_INPUT_KEY_END;
		case XK_BackSpace:
			return VEIL_INPUT_KEY_BACKSPACE;
		case XK_Delete:
		case XK_KP_Delete:
			return VEIL_INPUT_KEY_DELETE;
		case XK_Insert:
		case XK_KP_Insert:
			return VEIL_INPUT_KEY_INSERT;
		case XK_Return:
		case XK_KP_Enter:
			return VEIL_INPUT_KEY_RETURN;
		case XK_Escape:
			return VEIL_INPUT_KEY_ESCAPE;
		case XK_a:
		case XK_A:
			return VEIL_INPUT_KEY_A;
		case XK_c:
		case XK_C:
			return VEIL_INPUT_KEY_C;
		case XK_x:
		case XK_X:
			return VEIL_INPUT_KEY_X;
		case XK_v:
		case XK_V:
			return VEIL_INPUT_KEY_V;
		case XK_u:
		case XK_U:
			return VEIL_INPUT_KEY_U;
		case XK_k:
		case XK_K:
			return VEIL_INPUT_KEY_K;
		default:
			return VEIL_INPUT_KEY_CHAR;
	}
}

static void publishClipboard(Display *dpy, Window win, const char *text, int len, Time evTime)
{
	if (len <= 0)
	{
		return;
	}

	int copyLen = len < (int)sizeof(gClipboardBuf) - 1 ? len : (int)sizeof(gClipboardBuf) - 1;
	memcpy(gClipboardBuf, text, (size_t)copyLen);
	gClipboardBuf[copyLen] = '\0';
	gClipboardLen = copyLen;
	gClipboardOwned = true;

	if (dpy != NULL && win != None)
	{
		ensureClipboardAtoms(dpy);
		XSetSelectionOwner(dpy, gAtomClipboard, win, evTime);
		XFlush(dpy);
	}
}

void veilInputX11SetClipboard(Display *dpy, Window win, const char *text, Time evTime)
{
	if (text == NULL || text[0] == '\0')
	{
		return;
	}
	publishClipboard(dpy, win, text, (int)strlen(text), evTime);
}

VeilInputAction veilInputX11HandleKeyEvent(
	Display *dpy,
	Window win,
	VeilInput *in,
	const XKeyEvent *kev,
	double nowSec
)
{
	if (kev == NULL || in == NULL)
	{
		return VEIL_INPUT_ACTION_NONE;
	}

	XKeyEvent mutableKey = *kev;
	if (XFilterEvent((XEvent *)&mutableKey, win))
	{
		return VEIL_INPUT_ACTION_NONE;
	}

	KeySym sym = NoSymbol;
	char buf[128];
	char *dynBuf = NULL;
	const char *outStr = buf;
	int len = 0;

	if (dpy != NULL && win != None)
	{
		ensureInputContext(dpy, win);
	}

	if (gInputIc != NULL)
	{
		Status status = 0;
		len = Xutf8LookupString(gInputIc, &mutableKey, buf, (int)sizeof(buf) - 1, &sym, &status);
		if (status == XBufferOverflow && len > 0)
		{
			dynBuf = malloc((size_t)len + 1);
			if (dynBuf != NULL)
			{
				len = Xutf8LookupString(gInputIc, &mutableKey, dynBuf, len, &sym, &status);
				outStr = dynBuf;
			}
			else
			{
				len = 0;
			}
		}
		if (status == XLookupKeySym || (status != XLookupChars && status != XLookupBoth))
		{
			len = 0;
		}
	}
	else
	{
		len = XLookupString(&mutableKey, buf, (int)sizeof(buf) - 1, &sym, NULL);
	}

	if (len < 0)
	{
		len = 0;
	}
	if (dynBuf != NULL)
	{
		dynBuf[len] = '\0';
	}
	else
	{
		buf[len] = '\0';
	}

	unsigned int mods = veilInputX11Modifiers(kev->state);
	VeilInputKey mapped = mapXKeySym(sym);
	if (mapped == VEIL_INPUT_KEY_CHAR && (mods & VEIL_INPUT_MOD_CTRL) != 0 && dpy != NULL)
	{
		KeySym baseSym = XkbKeycodeToKeysym(dpy, (KeyCode)kev->keycode, 0, 0);
		mapped = mapXKeySym(baseSym);
	}

	VeilInputAction act = veilInputHandleKey(in, mapped, mods, outStr, len, nowSec);
	free(dynBuf);

	if (act == VEIL_INPUT_ACTION_COPY)
	{
		char tmp[VEIL_INPUT_MAX];
		int copied = veilInputCopySelection(in, tmp, (int)sizeof(tmp));
		publishClipboard(dpy, win, tmp, copied, kev->time);
	}
	else if (act == VEIL_INPUT_ACTION_CUT)
	{
		char tmp[VEIL_INPUT_MAX];
		if (veilInputCutSelection(in, tmp, (int)sizeof(tmp), nowSec))
		{
			publishClipboard(dpy, win, tmp, (int)strlen(tmp), kev->time);
			return VEIL_INPUT_ACTION_CHANGED;
		}
	}
	else if (act == VEIL_INPUT_ACTION_PASTE && dpy != NULL && win != None)
	{
		ensureClipboardAtoms(dpy);
		Window owner = XGetSelectionOwner(dpy, gAtomClipboard);
		if (owner == win && gClipboardOwned && gClipboardLen > 0)
		{
			if (veilInputInsertText(in, gClipboardBuf, gClipboardLen, nowSec))
			{
				return VEIL_INPUT_ACTION_CHANGED;
			}
			return VEIL_INPUT_ACTION_NONE;
		}

		if (owner != None)
		{
			gPendingPasteWin = win;
			XConvertSelection(dpy, gAtomClipboard, gAtomUtf8, gAtomPasteProp, win, kev->time);
			XFlush(dpy);
		}
		else if (gClipboardOwned && gClipboardLen > 0)
		{
			if (veilInputInsertText(in, gClipboardBuf, gClipboardLen, nowSec))
			{
				return VEIL_INPUT_ACTION_CHANGED;
			}
		}
	}

	return act;
}

bool veilInputX11HandleSelectionEvent(
	Display *dpy,
	const XEvent *ev,
	VeilInput *activeInput,
	double nowSec,
	bool *changedOut
)
{
	if (changedOut != NULL)
	{
		*changedOut = false;
	}
	if (dpy == NULL || ev == NULL)
	{
		return false;
	}

	ensureClipboardAtoms(dpy);

	if (ev->type == SelectionClear && ev->xselectionclear.selection == gAtomClipboard)
	{
		gClipboardOwned = false;
		gClipboardLen = 0;
		gClipboardBuf[0] = '\0';
		return true;
	}

	if (ev->type == SelectionRequest)
	{
		const XSelectionRequestEvent *req = &ev->xselectionrequest;
		XSelectionEvent reply;
		memset(&reply, 0, sizeof(reply));
		reply.type = SelectionNotify;
		reply.display = req->display;
		reply.requestor = req->requestor;
		reply.selection = req->selection;
		reply.target = req->target;
		reply.time = req->time;
		reply.property = None;

		if (req->selection == gAtomClipboard && gClipboardOwned)
		{
			Atom prop = req->property != None ? req->property : req->target;
			if (req->target == gAtomTargets)
			{
				Atom supported[3] = { gAtomTargets, gAtomUtf8, XA_STRING };
				XChangeProperty(dpy, req->requestor, prop, XA_ATOM, 32, PropModeReplace, (const unsigned char *)supported, 3);
				reply.property = prop;
			}
			else if (req->target == gAtomUtf8)
			{
				XChangeProperty(dpy, req->requestor, prop, gAtomUtf8, 8, PropModeReplace, (const unsigned char *)gClipboardBuf, gClipboardLen);
				reply.property = prop;
			}
			else if (req->target == XA_STRING)
			{
				char asciiBuf[VEIL_INPUT_MAX];
				int asciiLen = 0;
				for (int i = 0; i < gClipboardLen && asciiLen < VEIL_INPUT_MAX - 1; i++)
				{
					unsigned char ch = (unsigned char)gClipboardBuf[i];
					if (ch < 0x80u)
					{
						asciiBuf[asciiLen++] = (char)ch;
					}
					else if ((ch & 0xC0u) != 0x80u)
					{
						asciiBuf[asciiLen++] = '?';
					}
				}
				asciiBuf[asciiLen] = '\0';
				XChangeProperty(dpy, req->requestor, prop, XA_STRING, 8, PropModeReplace, (const unsigned char *)asciiBuf, asciiLen);
				reply.property = prop;
			}
		}

		XSendEvent(dpy, req->requestor, False, 0, (XEvent *)&reply);
		XFlush(dpy);
		return true;
	}

	if (ev->type == SelectionNotify)
	{
		const XSelectionEvent *sev = &ev->xselection;
		if (sev->selection != gAtomClipboard || sev->requestor != gPendingPasteWin)
		{
			return false;
		}
		gPendingPasteWin = None;

		if (sev->property == None || activeInput == NULL)
		{
			return true;
		}

		Atom actualType = None;
		int actualFormat = 0;
		unsigned long nitems = 0;
		unsigned long bytesAfter = 0;
		unsigned char *prop = NULL;
		if (XGetWindowProperty(
				dpy,
				sev->requestor,
				sev->property,
				0,
				65536,
				True,
				AnyPropertyType,
				&actualType,
				&actualFormat,
				&nitems,
				&bytesAfter,
				&prop
			) == Success && prop != NULL)
		{
			if (actualFormat == 8 && nitems > 0)
			{
				if (veilInputInsertText(activeInput, (const char *)prop, (int)nitems, nowSec))
				{
					if (changedOut != NULL)
					{
						*changedOut = true;
					}
				}
			}
			XFree(prop);
		}
		else if (prop != NULL)
		{
			XFree(prop);
		}

		return true;
	}

	return false;
}
