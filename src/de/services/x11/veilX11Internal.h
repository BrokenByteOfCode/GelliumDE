#ifndef VEIL_X11_INTERNAL_H
#define VEIL_X11_INTERNAL_H

#include <X11/Xlib.h>
#include <stdbool.h>

Atom veilX11InternAtom(Display *dpy, const char *name);
bool veilX11GetCardinals(Display *dpy, Window win, Atom prop, unsigned long **outData, unsigned long *outCount);
bool veilX11HasAtomInProperty(Display *dpy, Window win, Atom prop, Atom target);

#endif
