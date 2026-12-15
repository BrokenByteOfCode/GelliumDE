#!/usr/bin/env python3
import ctypes
import os
import select
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time

BUILD_DIR = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath("build")
MOBILE_W = 390
MOBILE_H = 844

libx11 = ctypes.CDLL("libX11.so.6")
libx11.XOpenDisplay.argtypes = [ctypes.c_char_p]
libx11.XOpenDisplay.restype = ctypes.c_void_p
libx11.XCloseDisplay.argtypes = [ctypes.c_void_p]
libx11.XCloseDisplay.restype = ctypes.c_int
libx11.XDefaultScreen.argtypes = [ctypes.c_void_p]
libx11.XDefaultScreen.restype = ctypes.c_int
libx11.XRootWindow.argtypes = [ctypes.c_void_p, ctypes.c_int]
libx11.XRootWindow.restype = ctypes.c_ulong
libx11.XDisplayWidth.argtypes = [ctypes.c_void_p, ctypes.c_int]
libx11.XDisplayWidth.restype = ctypes.c_int
libx11.XDisplayHeight.argtypes = [ctypes.c_void_p, ctypes.c_int]
libx11.XDisplayHeight.restype = ctypes.c_int
libx11.XInternAtom.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_int]
libx11.XInternAtom.restype = ctypes.c_ulong
libx11.XGetWindowProperty.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_long, ctypes.c_long,
	ctypes.c_int, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_void_p)
]
libx11.XGetWindowProperty.restype = ctypes.c_int
libx11.XFree.argtypes = [ctypes.c_void_p]
libx11.XQueryTree.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_void_p),
	ctypes.POINTER(ctypes.c_uint)
]
libx11.XGetGeometry.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int),
	ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint),
	ctypes.POINTER(ctypes.c_uint), ctypes.POINTER(ctypes.c_uint)
]
libx11.XGetWindowAttributes.argtypes = [ctypes.c_void_p, ctypes.c_ulong, ctypes.c_void_p]
libx11.XGetWindowAttributes.restype = ctypes.c_int


class XWindowAttributes(ctypes.Structure):
	_fields_ = [
		("x", ctypes.c_int),
		("y", ctypes.c_int),
		("width", ctypes.c_int),
		("height", ctypes.c_int),
		("border_width", ctypes.c_int),
		("depth", ctypes.c_int),
		("visual", ctypes.c_void_p),
		("root", ctypes.c_ulong),
		("c_class", ctypes.c_int),
		("bit_gravity", ctypes.c_int),
		("win_gravity", ctypes.c_int),
		("backing_store", ctypes.c_int),
		("backing_planes", ctypes.c_ulong),
		("backing_pixel", ctypes.c_ulong),
		("save_under", ctypes.c_int),
		("colormap", ctypes.c_ulong),
		("map_installed", ctypes.c_int),
		("map_state", ctypes.c_int),
		("all_event_masks", ctypes.c_long),
		("your_event_mask", ctypes.c_long),
		("do_not_propagate_mask", ctypes.c_long),
		("override_redirect", ctypes.c_int),
		("screen", ctypes.c_void_p),
	]


def get_window_prop_window(dpy, win, atom_name):
	atom = libx11.XInternAtom(dpy, atom_name.encode(), 0)
	actual_type = ctypes.c_ulong()
	actual_fmt = ctypes.c_int()
	nitems = ctypes.c_ulong()
	bytes_after = ctypes.c_ulong()
	prop = ctypes.c_void_p()
	res = libx11.XGetWindowProperty(
		dpy, win, atom, 0, 1, 0, 0,
		ctypes.byref(actual_type), ctypes.byref(actual_fmt),
		ctypes.byref(nitems), ctypes.byref(bytes_after), ctypes.byref(prop)
	)
	val = 0
	if res == 0 and prop.value and nitems.value >= 1:
		val = ctypes.cast(prop, ctypes.POINTER(ctypes.c_ulong))[0]
	if prop.value:
		libx11.XFree(prop)
	return val


def get_geometry(dpy, win):
	root = ctypes.c_ulong()
	x = ctypes.c_int()
	y = ctypes.c_int()
	w = ctypes.c_uint()
	h = ctypes.c_uint()
	bw = ctypes.c_uint()
	d = ctypes.c_uint()
	if libx11.XGetGeometry(dpy, win, ctypes.byref(root), ctypes.byref(x), ctypes.byref(y),
		ctypes.byref(w), ctypes.byref(h), ctypes.byref(bw), ctypes.byref(d)) == 0:
		return None
	return (x.value, y.value, w.value, h.value)


def spawn_display_server(argv, env=None):
	read_fd, write_fd = os.pipe()
	try:
		proc = subprocess.Popen(
			argv + ["-displayfd", str(write_fd)],
			env=env,
			pass_fds=(write_fd,),
			stdout=subprocess.DEVNULL,
			stderr=subprocess.DEVNULL
		)
	except BaseException:
		os.close(read_fd)
		os.close(write_fd)
		raise
	os.close(write_fd)
	buf = b""
	deadline = time.monotonic() + 10.0
	while time.monotonic() < deadline and b"\n" not in buf:
		if proc.poll() is not None:
			break
		ready, _, _ = select.select([read_fd], [], [], 0.2)
		if ready:
			chunk = os.read(read_fd, 64)
			if not chunk:
				break
			buf += chunk
	os.close(read_fd)
	displayNumber = buf.decode("ascii", errors="replace").strip()
	if not displayNumber.isdigit():
		if proc.poll() is None:
			proc.terminate()
			try:
				proc.wait(timeout=2)
			except subprocess.TimeoutExpired:
				proc.kill()
		raise RuntimeError(f"{argv[0]} did not report a display number (exit={proc.poll()}, data={buf!r})")
	return proc, ":" + displayNumber


def wait_for_display(disp_str, timeout=6.0):
	deadline = time.monotonic() + timeout
	while time.monotonic() < deadline:
		dpy = libx11.XOpenDisplay(disp_str.encode())
		if dpy:
			return dpy
		time.sleep(0.1)
	raise RuntimeError(f"Timed out waiting for Xephyr {disp_str}")


def wait_for_mapped_client(dpy, root, timeout=5.0, exclude=None):
	exclude = exclude or set()
	deadline = time.monotonic() + timeout
	while time.monotonic() < deadline:
		r_ret = ctypes.c_ulong()
		p_ret = ctypes.c_ulong()
		children = ctypes.c_void_p()
		nchildren = ctypes.c_uint()
		if libx11.XQueryTree(dpy, root, ctypes.byref(r_ret), ctypes.byref(p_ret), ctypes.byref(children), ctypes.byref(nchildren)) != 0 and children.value:
			arr = ctypes.cast(children, ctypes.POINTER(ctypes.c_ulong))
			for i in range(nchildren.value):
				w = arr[i]
				if w in exclude:
					continue
				attrs = XWindowAttributes()
				if libx11.XGetWindowAttributes(dpy, w, ctypes.byref(attrs)) != 0 and attrs.map_state == 2:
					geom = get_geometry(dpy, w)
					if geom and geom[2] >= 200 and geom[3] >= 200:
						libx11.XFree(children)
						return w, geom
			libx11.XFree(children)
		time.sleep(0.1)
	return 0, None


def stop_proc(proc):
	if proc is None or proc.poll() is not None:
		return
	proc.terminate()
	try:
		proc.wait(timeout=3.0)
	except subprocess.TimeoutExpired:
		proc.kill()
		proc.wait(timeout=2.0)


def main():
	if shutil.which("Xephyr") is None:
		print("SKIP: Xephyr not installed")
		return 0

	tmp_dir = tempfile.mkdtemp(prefix="gellium-mobile-test-")
	env = os.environ.copy()
	env["HOME"] = tmp_dir
	env["XDG_CONFIG_HOME"] = os.path.join(tmp_dir, ".config")
	env["XDG_DATA_HOME"] = os.path.join(tmp_dir, ".local", "share")
	env["XDG_RUNTIME_DIR"] = os.path.join(tmp_dir, "run")
	env["GELLIUM_RENDERER"] = "software"
	os.makedirs(env["XDG_CONFIG_HOME"], exist_ok=True)
	os.makedirs(env["XDG_DATA_HOME"], exist_ok=True)
	os.makedirs(env["XDG_RUNTIME_DIR"], exist_ok=True)

	xvfb = None
	xephyr = None
	wm = None
	shell = None
	settings = None
	canopener = None
	dpy = None

	try:
		hostEnv = os.environ.copy()
		if shutil.which("Xvfb") is not None:
			xvfb, hostDisplay = spawn_display_server(
				["Xvfb", "-screen", "0", f"{MOBILE_W}x{MOBILE_H}x24", "-ac", "-nolisten", "tcp"]
			)
			hostEnv["DISPLAY"] = hostDisplay

		xephyr, testDisplay = spawn_display_server(
			["Xephyr", "-screen", f"{MOBILE_W}x{MOBILE_H}", "-ac", "-noreset"],
			env=hostEnv
		)
		env["DISPLAY"] = testDisplay
		dpy = wait_for_display(testDisplay)
		scr = libx11.XDefaultScreen(dpy)
		root = libx11.XRootWindow(dpy, scr)
		assert libx11.XDisplayWidth(dpy, scr) == MOBILE_W
		assert libx11.XDisplayHeight(dpy, scr) == MOBILE_H

		wm = subprocess.Popen([os.path.join(BUILD_DIR, "gellium-wm")], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
		time.sleep(0.4)
		assert wm.poll() is None, "gellium-wm exited prematurely"

		env["GELLIUM_NO_AUTOSTART"] = "1"
		shell = subprocess.Popen([os.path.join(BUILD_DIR, "gellium-shell")], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
		time.sleep(1.0)
		assert shell.poll() is None, "gellium-shell exited prematurely"

		ctl = os.path.join(BUILD_DIR, "gellium-ctl")
		subprocess.run([ctl, "notify-test"], env=env, check=True, stdout=subprocess.DEVNULL)

		res_loc = subprocess.run([ctl, "locator"], env=env, check=True, capture_output=True, text=True)
		assert "opened" in res_loc.stdout, f"unexpected locator open reply: {res_loc.stdout}"
		time.sleep(0.5)
		res_loc_close = subprocess.run([ctl, "locator"], env=env, check=True, capture_output=True, text=True)
		assert "closed" in res_loc_close.stdout, f"unexpected locator close reply: {res_loc_close.stdout}"

		settings = subprocess.Popen([os.path.join(BUILD_DIR, "gellium-settings")], env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

		settings_win = 0
		deadline = time.monotonic() + 5.0
		while time.monotonic() < deadline:
			settings_win = get_window_prop_window(dpy, root, "_GELLIUM_SETTINGS_WIN")
			if settings_win:
				break
			time.sleep(0.1)
		assert settings_win != 0, "gellium-settings window was not mapped in mobile session"

		geom = get_geometry(dpy, settings_win)
		assert geom is not None, "failed to query gellium-settings geometry"
		_, _, sw, sh = geom
		assert sw <= MOBILE_W, f"gellium-settings width {sw} exceeds mobile width {MOBILE_W}"
		assert sh <= MOBILE_H, f"gellium-settings height {sh} exceeds mobile height {MOBILE_H}"

		stop_proc(settings)
		settings = None
		time.sleep(0.2)

		canopener = subprocess.Popen(
			[os.path.join(BUILD_DIR, "gellium-canopener"), "--mode", "open", "--dir", tmp_dir],
			env=env,
			stdout=subprocess.DEVNULL,
			stderr=subprocess.DEVNULL,
		)
		co_win, co_geom = wait_for_mapped_client(dpy, root, timeout=5.0, exclude={settings_win})
		assert co_win != 0 and co_geom is not None, "gellium-canopener window did not map on mobile"
		_, _, cw, ch = co_geom
		assert cw <= MOBILE_W, f"gellium-canopener width {cw} exceeds mobile width {MOBILE_W}"
		assert ch <= MOBILE_H, f"gellium-canopener height {ch} exceeds mobile height {MOBILE_H}"

		print(f"GelliumMobile PASS: screen={MOBILE_W}x{MOBILE_H} settings={sw}x{sh} canopener={cw}x{ch}")
		return 0
	finally:
		stop_proc(canopener)
		stop_proc(settings)
		stop_proc(shell)
		stop_proc(wm)
		if dpy:
			libx11.XCloseDisplay(dpy)
		stop_proc(xephyr)
		stop_proc(xvfb)
		shutil.rmtree(tmp_dir, ignore_errors=True)


if __name__ == "__main__":
	sys.exit(main())
