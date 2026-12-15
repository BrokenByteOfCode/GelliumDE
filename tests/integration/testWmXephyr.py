#!/usr/bin/env python3
import argparse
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
from PIL import Image

def parse_args():
	parser = argparse.ArgumentParser()
	parser.add_argument("build_dir", nargs="?", default=os.path.abspath("build"))
	parser.add_argument("--suite", choices=["all", "windows", "geometry", "lifecycle"], default="all")
	return parser.parse_args()


ARGS = parse_args()
BUILD_DIR = ARGS.build_dir
SUITE = ARGS.suite
SCREENSHOT_DIR = os.environ.get("GELLIUM_TEST_SCREENSHOT_DIR", "")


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
libx11.XCreateSimpleWindow.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
	ctypes.c_uint, ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_ulong
]
libx11.XCreateSimpleWindow.restype = ctypes.c_ulong
libx11.XMapWindow.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
libx11.XRaiseWindow.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
libx11.XDestroyWindow.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
libx11.XFlush.argtypes = [ctypes.c_void_p]
libx11.XSync.argtypes = [ctypes.c_void_p, ctypes.c_int]
libx11.XFree.argtypes = [ctypes.c_void_p]
libx11.XChangeProperty.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_ulong,
	ctypes.c_int, ctypes.c_int, ctypes.c_void_p, ctypes.c_int
]
libx11.XGetWindowProperty.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_long, ctypes.c_long,
	ctypes.c_int, ctypes.c_ulong, ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_ulong),
	ctypes.POINTER(ctypes.c_ulong), ctypes.POINTER(ctypes.c_void_p)
]
libx11.XGetWindowProperty.restype = ctypes.c_int
libx11.XSendEvent.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_long, ctypes.c_void_p
]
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
libx11.XTranslateCoordinates.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
	ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_int), ctypes.POINTER(ctypes.c_ulong)
]
libx11.XGetImage.argtypes = [
	ctypes.c_void_p, ctypes.c_ulong, ctypes.c_int, ctypes.c_int,
	ctypes.c_uint, ctypes.c_uint, ctypes.c_ulong, ctypes.c_int
]
libx11.XGetImage.restype = ctypes.c_void_p
libx11.XDestroyImage.argtypes = [ctypes.c_void_p]


class XImage(ctypes.Structure):
	_fields_ = [
		("width", ctypes.c_int),
		("height", ctypes.c_int),
		("xoffset", ctypes.c_int),
		("format", ctypes.c_int),
		("data", ctypes.POINTER(ctypes.c_ubyte)),
		("byte_order", ctypes.c_int),
		("bitmap_unit", ctypes.c_int),
		("bitmap_bit_order", ctypes.c_int),
		("bitmap_pad", ctypes.c_int),
		("depth", ctypes.c_int),
		("bytes_per_line", ctypes.c_int),
		("bits_per_pixel", ctypes.c_int),
		("red_mask", ctypes.c_ulong),
		("green_mask", ctypes.c_ulong),
		("blue_mask", ctypes.c_ulong),
	]


libxtst = ctypes.CDLL("libXtst.so.6")
libxtst.XTestFakeMotionEvent.argtypes = [ctypes.c_void_p, ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_ulong]
libxtst.XTestFakeButtonEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
libxtst.XTestFakeKeyEvent.argtypes = [ctypes.c_void_p, ctypes.c_uint, ctypes.c_int, ctypes.c_ulong]
libx11.XKeysymToKeycode.argtypes = [ctypes.c_void_p, ctypes.c_ulong]
libx11.XKeysymToKeycode.restype = ctypes.c_uint
libx11.XStringToKeysym.argtypes = [ctypes.c_char_p]
libx11.XStringToKeysym.restype = ctypes.c_ulong


def drag_mouse(dpy, x0, y0, x1, y1, button=1):
	libxtst.XTestFakeMotionEvent(dpy, -1, x0, y0, 0)
	libx11.XFlush(dpy)
	time.sleep(0.03)
	libxtst.XTestFakeButtonEvent(dpy, button, 1, 0)
	libx11.XFlush(dpy)
	time.sleep(0.03)
	steps = 4
	for i in range(1, steps + 1):
		mx = x0 + ((x1 - x0) * i) // steps
		my = y0 + ((y1 - y0) * i) // steps
		libxtst.XTestFakeMotionEvent(dpy, -1, mx, my, 0)
		libx11.XFlush(dpy)
		time.sleep(0.02)
	libxtst.XTestFakeButtonEvent(dpy, button, 0, 0)
	libx11.XFlush(dpy)
	time.sleep(0.06)


def press_combo(dpy, keysyms):
	codes = [libx11.XKeysymToKeycode(dpy, libx11.XStringToKeysym(k.encode("ascii"))) for k in keysyms]
	for c in codes[:-1]:
		libxtst.XTestFakeKeyEvent(dpy, c, 1, 0)
	libx11.XFlush(dpy)
	time.sleep(0.02)
	libxtst.XTestFakeKeyEvent(dpy, codes[-1], 1, 0)
	libx11.XFlush(dpy)
	time.sleep(0.04)
	for c in reversed(codes):
		libxtst.XTestFakeKeyEvent(dpy, c, 0, 0)
	libx11.XFlush(dpy)
	time.sleep(0.08)


def atom(dpy, name):
	return libx11.XInternAtom(dpy, name.encode("ascii"), 0)


def get_prop_longs(dpy, win, prop_name):
	a = atom(dpy, prop_name)
	actual_type = ctypes.c_ulong(0)
	actual_fmt = ctypes.c_int(0)
	nitems = ctypes.c_ulong(0)
	bytes_after = ctypes.c_ulong(0)
	data = ctypes.c_void_p(0)
	rc = libx11.XGetWindowProperty(
		dpy, win, a, 0, 128, 0, 0,
		ctypes.byref(actual_type), ctypes.byref(actual_fmt),
		ctypes.byref(nitems), ctypes.byref(bytes_after), ctypes.byref(data)
	)
	if rc != 0 or not data.value or actual_fmt.value != 32:
		if data.value:
			libx11.XFree(data)
		return []
	arr = (ctypes.c_ulong * nitems.value).from_address(data.value)
	res = [int(arr[i]) for i in range(nitems.value)]
	libx11.XFree(data)
	return res


def get_prop_str(dpy, win, prop_name):
	a = atom(dpy, prop_name)
	actual_type = ctypes.c_ulong(0)
	actual_fmt = ctypes.c_int(0)
	nitems = ctypes.c_ulong(0)
	bytes_after = ctypes.c_ulong(0)
	data = ctypes.c_void_p(0)
	rc = libx11.XGetWindowProperty(
		dpy, win, a, 0, 128, 0, 0,
		ctypes.byref(actual_type), ctypes.byref(actual_fmt),
		ctypes.byref(nitems), ctypes.byref(bytes_after), ctypes.byref(data)
	)
	if rc != 0 or not data.value or actual_fmt.value != 8:
		if data.value:
			libx11.XFree(data)
		return ""
	raw = ctypes.string_at(data.value, nitems.value)
	libx11.XFree(data)
	return raw.decode("utf-8", errors="replace")


def send_client_message(dpy, root, target_win, msg_atom, data_longs):
	buf = bytearray(192)
	struct.pack_into("@i", buf, 0, 33)
	struct.pack_into("@Q", buf, 24, dpy)
	struct.pack_into("@Q", buf, 32, target_win)
	struct.pack_into("@Q", buf, 40, msg_atom)
	struct.pack_into("@i", buf, 48, 32)
	for i in range(min(5, len(data_longs))):
		struct.pack_into("@q", buf, 56 + i * 8, data_longs[i])
	c_buf = (ctypes.c_char * len(buf)).from_buffer(buf)
	mask = (1 << 20) | (1 << 19)
	libx11.XSendEvent(dpy, root, 0, mask, ctypes.byref(c_buf))
	libx11.XFlush(dpy)


def get_window_parent_and_rect(dpy, root, win):
	r_ret = ctypes.c_ulong(0)
	p_ret = ctypes.c_ulong(0)
	children = ctypes.c_void_p(0)
	nchildren = ctypes.c_uint(0)
	libx11.XQueryTree(dpy, win, ctypes.byref(r_ret), ctypes.byref(p_ret), ctypes.byref(children), ctypes.byref(nchildren))
	if children.value:
		libx11.XFree(children)
	target = p_ret.value if p_ret.value and p_ret.value != root else win
	gx = ctypes.c_int(0)
	gy = ctypes.c_int(0)
	gw = ctypes.c_uint(0)
	gh = ctypes.c_uint(0)
	gb = ctypes.c_uint(0)
	gd = ctypes.c_uint(0)
	libx11.XGetGeometry(dpy, target, ctypes.byref(r_ret), ctypes.byref(gx), ctypes.byref(gy), ctypes.byref(gw), ctypes.byref(gh), ctypes.byref(gb), ctypes.byref(gd))
	return p_ret.value, (gx.value, gy.value, gw.value, gh.value)


def get_root_child_by_title(dpy, root, title):
	r_ret = ctypes.c_ulong(0)
	p_ret = ctypes.c_ulong(0)
	children = ctypes.c_void_p(0)
	nchildren = ctypes.c_uint(0)
	if not libx11.XQueryTree(dpy, root, ctypes.byref(r_ret), ctypes.byref(p_ret), ctypes.byref(children), ctypes.byref(nchildren)):
		return 0
	window_ids = ctypes.cast(children, ctypes.POINTER(ctypes.c_ulong)) if children.value else []
	match = next((window_ids[index] for index in range(nchildren.value) if get_prop_str(dpy, window_ids[index], "_NET_WM_NAME") == title), 0)
	if children.value:
		libx11.XFree(children)
	return match


def get_root_window_order(dpy, root):
	r_ret = ctypes.c_ulong(0)
	p_ret = ctypes.c_ulong(0)
	children = ctypes.c_void_p(0)
	nchildren = ctypes.c_uint(0)
	if not libx11.XQueryTree(dpy, root, ctypes.byref(r_ret), ctypes.byref(p_ret), ctypes.byref(children), ctypes.byref(nchildren)):
		return []
	window_ids = ctypes.cast(children, ctypes.POINTER(ctypes.c_ulong)) if children.value else []
	order = [window_ids[index] for index in range(nchildren.value)]
	if children.value:
		libx11.XFree(children)
	return order


def get_client_abs_rect(dpy, root, win):
	r_ret = ctypes.c_ulong(0)
	gx = ctypes.c_int(0)
	gy = ctypes.c_int(0)
	gw = ctypes.c_uint(0)
	gh = ctypes.c_uint(0)
	gb = ctypes.c_uint(0)
	gd = ctypes.c_uint(0)
	libx11.XGetGeometry(dpy, win, ctypes.byref(r_ret), ctypes.byref(gx), ctypes.byref(gy), ctypes.byref(gw), ctypes.byref(gh), ctypes.byref(gb), ctypes.byref(gd))
	tx = ctypes.c_int(0)
	ty = ctypes.c_int(0)
	child = ctypes.c_ulong(0)
	libx11.XTranslateCoordinates(dpy, win, root, 0, 0, ctypes.byref(tx), ctypes.byref(ty), ctypes.byref(child))
	return (tx.value, ty.value, gw.value, gh.value)


def get_root_pixel(dpy, root, x, y):
	image = libx11.XGetImage(dpy, root, x, y, 1, 1, 0xFFFFFFFF, 2)
	if not image:
		return None
	ximage = XImage.from_address(image)
	pixel = tuple(ctypes.string_at(ximage.data, 3))
	libx11.XDestroyImage(image)
	return pixel


def capture_png(dpy, root, out_path):
	screen = libx11.XDefaultScreen(dpy)
	w = libx11.XDisplayWidth(dpy, screen)
	h = libx11.XDisplayHeight(dpy, screen)
	img_ptr = libx11.XGetImage(dpy, root, 0, 0, w, h, 0xFFFFFFFF, 2)
	if not img_ptr:
		return False
	ximg = XImage.from_address(img_ptr)
	raw = ctypes.string_at(ximg.data, ximg.bytes_per_line * h)
	pil = Image.frombuffer("RGB", (w, h), raw, "raw", "BGRX", ximg.bytes_per_line, 1)
	pil.save(out_path)
	libx11.XDestroyImage(img_ptr)
	return True


def wait_until(fn, timeout=4.0, step=0.05):
	deadline = time.monotonic() + timeout
	while time.monotonic() < deadline:
		if fn():
			return True
		time.sleep(step)
	return False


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


def main():
	if shutil.which("Xephyr") is None:
		print("SKIP: Xephyr not installed")
		return 0

	tmp_home = tempfile.mkdtemp(prefix="gellium-wm-test-")
	procs = []
	dpy = None

	try:
		env = os.environ.copy()
		env["HOME"] = tmp_home
		env["XDG_RUNTIME_DIR"] = tmp_home
		env["GELLIUM_DISABLE_SYSTEM_THEME_SYNC"] = "1"
		os.makedirs(os.path.join(tmp_home, ".config", "gellium"), exist_ok=True)

		hostEnv = os.environ.copy()
		if shutil.which("Xvfb") is not None:
			xvfb, hostDisplay = spawn_display_server(
				["Xvfb", "-screen", "0", "1600x760x24", "-ac", "-nolisten", "tcp"]
			)
			procs.append(xvfb)
			hostEnv["DISPLAY"] = hostDisplay

		xephyr, testDisplay = spawn_display_server(
			["Xephyr", "-ac", "-br", "-noreset", "-screen", "1600x760"],
			env=hostEnv
		)
		procs.append(xephyr)
		env["DISPLAY"] = testDisplay
		time.sleep(0.9)

		subprocess.run(["xrandr", "--display", testDisplay, "--setmonitor", "MonLeft", "1000/260x700/180+0+60", "default"], check=True)
		subprocess.run(["xrandr", "--display", testDisplay, "--setmonitor", "MonRight", "600/160x580/150+1000+0", "none"], check=True)

		wm = subprocess.Popen([os.path.join(BUILD_DIR, "gellium-wm")], env=env)
		procs.append(wm)
		env["GELLIUM_WM_PID"] = str(wm.pid)
		time.sleep(0.45)

		env["GELLIUM_NO_AUTOSTART"] = "1"
		shell = subprocess.Popen([os.path.join(BUILD_DIR, "gellium-shell"), "--no-boot-splash"], env=env)
		procs.append(shell)
		time.sleep(0.7)

		dpy = libx11.XOpenDisplay(testDisplay.encode("ascii"))
		assert dpy, "failed to connect to Xephyr display"
		root = libx11.XRootWindow(dpy, libx11.XDefaultScreen(dpy))
		libxtst.XTestFakeMotionEvent(dpy, -1, 300, 300, 0)
		libx11.XFlush(dpy)

		check_ids = get_prop_longs(dpy, root, "_NET_SUPPORTING_WM_CHECK")
		assert len(check_ids) == 1, f"expected _NET_SUPPORTING_WM_CHECK, got {check_ids}"
		wm_name = get_prop_str(dpy, check_ids[0], "_NET_WM_NAME")
		assert wm_name == "GelliumWM", f"expected GelliumWM, got {wm_name!r}"

		num_desktops = get_prop_longs(dpy, root, "_NET_NUMBER_OF_DESKTOPS")
		assert num_desktops == [1], f"expected 1 desktop (no workspaces), got {num_desktops}"

		assert wait_until(lambda: len(get_prop_longs(dpy, root, "_NET_WORKAREA")) >= 4 and get_prop_longs(dpy, root, "_NET_WORKAREA")[1] >= 92), \
			f"workarea did not reserve top bar strut: {get_prop_longs(dpy, root, '_NET_WORKAREA')}"

		win1 = libx11.XCreateSimpleWindow(dpy, root, 80, 140, 480, 320, 0, 0, 0x1E2530)
		title1 = b"Gellium Editor"
		libx11.XChangeProperty(dpy, win1, atom(dpy, "_NET_WM_NAME"), atom(dpy, "UTF8_STRING"), 8, 0, title1, len(title1))
		libx11.XMapWindow(dpy, win1)
		libx11.XFlush(dpy)

		assert wait_until(lambda: win1 in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), "win1 not managed"
		parent1, frame_rect1 = get_window_parent_and_rect(dpy, root, win1)
		assert parent1 != root, "win1 was not reparented into a frame"
		ext1 = get_prop_longs(dpy, win1, "_NET_FRAME_EXTENTS")
		assert ext1 == [0, 0, 30, 0], f"unexpected frame extents for decorated window: {ext1}"

		win_csd = libx11.XCreateSimpleWindow(dpy, root, 580, 180, 340, 240, 0, 0, 0x263240)
		title_csd = b"Borderless App"
		libx11.XChangeProperty(dpy, win_csd, atom(dpy, "_NET_WM_NAME"), atom(dpy, "UTF8_STRING"), 8, 0, title_csd, len(title_csd))
		motif = (ctypes.c_ulong * 5)(2, 0, 0, 0, 0)
		libx11.XChangeProperty(dpy, win_csd, atom(dpy, "_MOTIF_WM_HINTS"), atom(dpy, "_MOTIF_WM_HINTS"), 32, 0, motif, 5)
		libx11.XMapWindow(dpy, win_csd)
		libx11.XFlush(dpy)

		assert wait_until(lambda: win_csd in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), "win_csd not managed"
		parent_csd, _ = get_window_parent_and_rect(dpy, root, win_csd)
		assert parent_csd == root, f"CSD borderless window should stay direct child of root, got parent {hex(parent_csd)}"
		ext_csd = get_prop_longs(dpy, win_csd, "_NET_FRAME_EXTENTS")
		assert ext_csd == [0, 0, 0, 0], f"CSD borderless window should have 0 extents, got {ext_csd}"

		win_right = libx11.XCreateSimpleWindow(dpy, root, 1060, 80, 420, 300, 0, 0, 0x222A35)
		title_r = b"Right Display Window"
		libx11.XChangeProperty(dpy, win_right, atom(dpy, "_NET_WM_NAME"), atom(dpy, "UTF8_STRING"), 8, 0, title_r, len(title_r))
		libx11.XMapWindow(dpy, win_right)
		libx11.XFlush(dpy)
		assert wait_until(lambda: win_right in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), "win_right not managed"
		send_client_message(dpy, root, win_right, atom(dpy, "_NET_MOVERESIZE_WINDOW"), [(1 << 8) | (1 << 9) | (1 << 10) | (1 << 11), 1040, 80, 460, 320])
		time.sleep(0.15)

		if SUITE in ("all", "windows"):
			stack_low = libx11.XCreateSimpleWindow(dpy, root, 1450, 480, 100, 100, 0, 0, 0x245080)
			stack_high = libx11.XCreateSimpleWindow(dpy, root, 1450, 480, 100, 100, 0, 0, 0x70B030)
			for win in (stack_low, stack_high):
				motif = (ctypes.c_ulong * 5)(2, 0, 0, 0, 0)
				libx11.XChangeProperty(dpy, win, atom(dpy, "_MOTIF_WM_HINTS"), atom(dpy, "_MOTIF_WM_HINTS"), 32, 0, motif, 5)
			libx11.XMapWindow(dpy, stack_low)
			libx11.XMapWindow(dpy, stack_high)
			libx11.XFlush(dpy)
			assert wait_until(lambda: stack_low in get_prop_longs(dpy, root, "_NET_CLIENT_LIST") and stack_high in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), \
				"overlapping stack test windows were not managed"
			for win in (stack_low, stack_high):
				send_client_message(dpy, root, win, atom(dpy, "_NET_MOVERESIZE_WINDOW"), [(1 << 8) | (1 << 9) | (1 << 10) | (1 << 11), 1450, 480, 100, 100])
			send_client_message(dpy, root, stack_high, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			assert wait_until(lambda: get_root_pixel(dpy, root, 1475, 505) == (0x30, 0xB0, 0x70)), \
				f"focused top window was not composited above its sibling: pixel={get_root_pixel(dpy, root, 1475, 505)} " \
				f"active={get_prop_longs(dpy, root, '_NET_ACTIVE_WINDOW')} rects={get_client_abs_rect(dpy, root, stack_low)}/{get_client_abs_rect(dpy, root, stack_high)} " \
				f"stack positions={get_root_window_order(dpy, root).index(stack_low)}/{get_root_window_order(dpy, root).index(stack_high)}"
			libx11.XRaiseWindow(dpy, stack_low)
			libx11.XFlush(dpy)
			assert wait_until(lambda: get_root_pixel(dpy, root, 1475, 505) == (0x80, 0x50, 0x24)), \
				f"client XRaiseWindow request was ignored: {get_root_pixel(dpy, root, 1475, 505)}"
			send_client_message(dpy, root, stack_low, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			assert wait_until(lambda: get_root_pixel(dpy, root, 1475, 505) == (0x80, 0x50, 0x24)), \
				f"restacked window did not appear above its sibling: {get_root_pixel(dpy, root, 1475, 505)}"
			libx11.XDestroyWindow(dpy, stack_low)
			libx11.XDestroyWindow(dpy, stack_high)
			libx11.XFlush(dpy)

			if SCREENSHOT_DIR:
				os.makedirs(SCREENSHOT_DIR, exist_ok=True)
				capture_png(dpy, root, os.path.join(SCREENSHOT_DIR, "wm_dark.png"))

			ctl_bin = os.path.join(BUILD_DIR, "gellium-ctl")
			status_out = subprocess.run([ctl_bin, "status"], env=env, capture_output=True, text=True, check=True).stdout
			assert "GelliumDE Status" in status_out and "gellium-wm" in status_out and "native (gellium-wm)" in status_out, \
				f"unexpected status output: {status_out!r}"
			mons_out = subprocess.run([ctl_bin, "monitors"], env=env, capture_output=True, text=True, check=True).stdout
			assert "MonLeft" in mons_out and "MonRight" in mons_out, f"unexpected monitors output: {mons_out!r}"
			wins_out = subprocess.run([ctl_bin, "windows"], env=env, capture_output=True, text=True, check=True).stdout
			assert "Gellium Editor" in wins_out and "Right Display Window" in wins_out, f"unexpected windows output: {wins_out!r}"
			bad_res = subprocess.run([ctl_bin, "not-a-real-cmd"], env=env, capture_output=True, text=True)
			assert bad_res.returncode == 1 and "ERR:" in bad_res.stderr, f"expected ERR on unknown command: {bad_res.returncode} {bad_res.stderr!r}"
			subprocess.run([ctl_bin, "launcher"], env=env, check=True)
			assert wait_until(lambda: get_root_child_by_title(dpy, root, "Locator") != 0), "locator did not open for shortcut test"
			press_combo(dpy, ["Super_L", "c"])
			assert wait_until(lambda: get_root_child_by_title(dpy, root, "Gellium Control") != 0), \
				"Super+C did not open Control Center while launcher was focused"
			subprocess.run([ctl_bin, "control"], env=env, check=True)

			sw_res = subprocess.run([ctl_bin, "switcher-next"], env=env, capture_output=True, text=True, check=True).stdout
			assert "Switcher:" in sw_res and "(2/3)" in sw_res, f"unexpected switcher output: {sw_res!r}"
			time.sleep(0.35)
			if SCREENSHOT_DIR:
				capture_png(dpy, root, os.path.join(SCREENSHOT_DIR, "wm_switcher.png"))
			press_combo(dpy, ["Return"])
			time.sleep(0.15)
			assert get_prop_longs(dpy, root, "_NET_ACTIVE_WINDOW") != [win_right], "switcher Return did not activate selected window"

			settings_path = os.path.join(tmp_home, ".config", "gellium", "settings.conf")
			with open(settings_path, "w", encoding="utf-8") as f:
				f.write("switcherAllMonitors=0\ndockAllMonitors=0\n")
			subprocess.run([ctl_bin, "reload"], env=env, check=True)
			time.sleep(0.25)
			sw_filtered = subprocess.run([ctl_bin, "switcher-next"], env=env, capture_output=True, text=True, check=True).stdout
			assert "(2/2)" in sw_filtered, f"active-display switcher filter expected 2 windows on MonLeft, got: {sw_filtered!r}"
			subprocess.run([ctl_bin, "switcher-close"], env=env, check=True)
			with open(settings_path, "w", encoding="utf-8") as f:
				f.write("switcherAllMonitors=1\ndockAllMonitors=1\n")
			subprocess.run([ctl_bin, "reload"], env=env, check=True)
			time.sleep(0.2)

		if SUITE in ("all", "geometry"):
			send_client_message(dpy, root, win1, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[1, atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ"), atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT"), 1, 0]
			)
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == (0, 92, 1000, 668)), \
				f"maximize did not respect left bar strut: {get_window_parent_and_rect(dpy, root, win1)[1]}"
			time.sleep(0.7)
			max_img = libx11.XGetImage(dpy, root, 999, 759, 1, 1, 0xFFFFFFFF, 2)
			assert max_img, "failed to sample maximized corner"
			max_ximg = XImage.from_address(max_img)
			max_px = ctypes.string_at(max_ximg.data, 4)
			libx11.XDestroyImage(max_img)
			assert max_px[0] == 0x30 and max_px[1] == 0x25 and max_px[2] == 0x1E, \
				f"maximized bottom-right corner (999,759) is still rounded: {list(max_px)}"

			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[1, atom(dpy, "_NET_WM_STATE_FULLSCREEN"), 0, 1, 0]
			)
			assert wait_until(lambda: get_client_abs_rect(dpy, root, win1) == (0, 60, 1000, 700)), \
				f"fullscreen did not fill full MonLeft: {get_client_abs_rect(dpy, root, win1)}"
			assert get_prop_longs(dpy, win1, "_NET_FRAME_EXTENTS") == [0, 0, 0, 0], "fullscreen should hide frame extents"
			fs_atom = atom(dpy, "_NET_WM_STATE_FULLSCREEN")
			fs_parent, _ = get_window_parent_and_rect(dpy, root, win1)
			assert fs_atom in get_prop_longs(dpy, fs_parent, "_NET_WM_STATE"), "fullscreen atom not mirrored on frame for compositor"
			time.sleep(0.15)
			fs_img = libx11.XGetImage(dpy, root, 0, 60, 4, 4, 0xFFFFFFFF, 2)
			assert fs_img, "failed to sample fullscreen corner"
			fs_ximg = XImage.from_address(fs_img)
			corner_px = ctypes.string_at(fs_ximg.data, 4)
			libx11.XDestroyImage(fs_img)
			assert corner_px[0] == 0x30 and corner_px[1] == 0x25 and corner_px[2] == 0x1E, \
				f"fullscreen corner (0,60) is rounded/not opaque fill color: {list(corner_px)}"

			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[0, atom(dpy, "_NET_WM_STATE_FULLSCREEN"), 0, 1, 0]
			)
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[0, atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ"), atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT"), 1, 0]
			)
			assert wait_until(lambda: get_prop_longs(dpy, win1, "_NET_FRAME_EXTENTS") == [0, 0, 30, 0]), "unfullscreen did not restore frame extents"

			send_client_message(dpy, root, win1, atom(dpy, "_NET_MOVERESIZE_WINDOW"), [(1 << 8) | (1 << 9) | (1 << 10) | (1 << 11), 200, 200, 400, 300])
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == (200, 200, 400, 330)), \
				f"_NET_MOVERESIZE_WINDOW failed: {get_window_parent_and_rect(dpy, root, win1)[1]}"

			edges = [
				("top-left", 198, 198, 168, 178, (170, 180, 430, 350)),
				("top", 380, 178, 380, 158, (170, 160, 430, 370)),
				("top-right", 602, 158, 632, 178, (170, 180, 460, 350)),
				("right", 632, 340, 652, 340, (170, 180, 480, 350)),
				("bottom-right", 652, 532, 672, 552, (170, 180, 500, 370)),
				("bottom", 400, 552, 400, 572, (170, 180, 500, 390)),
				("bottom-left", 168, 572, 148, 552, (150, 180, 520, 370)),
				("left", 148, 340, 168, 340, (170, 180, 500, 370)),
			]
			for name, x0, y0, x1, y1, expected in edges:
				drag_mouse(dpy, x0, y0, x1, y1, 1)
				assert wait_until(lambda exp=expected: get_window_parent_and_rect(dpy, root, win1)[1] == exp), \
					f"8-way edge resize {name} failed: got {get_window_parent_and_rect(dpy, root, win1)[1]} expected {expected}"

			libxtst.XTestFakeMotionEvent(dpy, -1, 350, 195, 0)
			libx11.XFlush(dpy)
			time.sleep(0.03)
			for _ in range(2):
				libxtst.XTestFakeButtonEvent(dpy, 1, 1, 0)
				libx11.XFlush(dpy)
				time.sleep(0.05)
				libxtst.XTestFakeButtonEvent(dpy, 1, 0, 0)
				libx11.XFlush(dpy)
				time.sleep(0.06)
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == (0, 92, 1000, 668)), \
				f"double-click titlebar did not maximize below bar: {get_window_parent_and_rect(dpy, root, win1)[1]}"

			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[1, atom(dpy, "_NET_WM_STATE_FULLSCREEN"), 0, 1, 0]
			)
			assert wait_until(lambda: get_client_abs_rect(dpy, root, win1) == (0, 60, 1000, 700)), "fullscreen before monitor move failed"
			press_combo(dpy, ["Super_L", "Shift_L", "Right"])
			assert wait_until(lambda: get_client_abs_rect(dpy, root, win1) == (1000, 0, 600, 580)), \
				f"cross-monitor fullscreen move did not resize 1000x700 -> 600x580: {get_client_abs_rect(dpy, root, win1)}"
			press_combo(dpy, ["Super_L", "Shift_L", "Left"])
			assert wait_until(lambda: get_client_abs_rect(dpy, root, win1) == (0, 60, 1000, 700)), \
				f"cross-monitor fullscreen return did not resize 600x580 -> 1000x700: {get_client_abs_rect(dpy, root, win1)}"
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[0, atom(dpy, "_NET_WM_STATE_FULLSCREEN"), 0, 1, 0]
			)
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[0, atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ"), atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT"), 1, 0]
			)
			send_client_message(dpy, root, win1, atom(dpy, "_NET_MOVERESIZE_WINDOW"), [(1 << 8) | (1 << 9) | (1 << 10) | (1 << 11), 60, 130, 520, 360])
			assert wait_until(lambda: get_client_abs_rect(dpy, root, win1) == (60, 160, 520, 360)), "restore after cross-monitor test failed"

		if SUITE in ("all", "lifecycle"):
			send_client_message(dpy, root, win1, atom(dpy, "WM_CHANGE_STATE"), [3, 0, 0, 0, 0])
			hidden_atom = atom(dpy, "_NET_WM_STATE_HIDDEN")
			assert wait_until(lambda: hidden_atom in get_prop_longs(dpy, win1, "_NET_WM_STATE")), "minimize did not set HIDDEN"
			send_client_message(dpy, root, win1, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			assert wait_until(lambda: hidden_atom not in get_prop_longs(dpy, win1, "_NET_WM_STATE")), "restore did not clear HIDDEN"

			send_client_message(dpy, root, win_csd, atom(dpy, "WM_CHANGE_STATE"), [3, 0, 0, 0, 0])
			assert wait_until(lambda: hidden_atom in get_prop_longs(dpy, win_csd, "_NET_WM_STATE")), "CSD minimize failed"
			assert win_csd in get_prop_longs(dpy, root, "_NET_CLIENT_LIST"), "CSD window unmanaged on minimize"
			send_client_message(dpy, root, win_csd, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			assert wait_until(lambda: hidden_atom not in get_prop_longs(dpy, win_csd, "_NET_WM_STATE")), "CSD restore failed"

			motif_off = (ctypes.c_ulong * 5)(2, 0, 0, 0, 0)
			libx11.XChangeProperty(dpy, win_right, atom(dpy, "_MOTIF_WM_HINTS"), atom(dpy, "_MOTIF_WM_HINTS"), 32, 0, motif_off, 5)
			libx11.XFlush(dpy)
			assert wait_until(lambda: get_prop_longs(dpy, win_right, "_NET_FRAME_EXTENTS") == [0, 0, 0, 0]), "dynamic _MOTIF_WM_HINTS disable frame failed"
			assert get_window_parent_and_rect(dpy, root, win_right)[0] == root, "dynamic CSD window not unparented to root"
			motif_on = (ctypes.c_ulong * 5)(2, 0, 1, 0, 0)
			libx11.XChangeProperty(dpy, win_right, atom(dpy, "_MOTIF_WM_HINTS"), atom(dpy, "_MOTIF_WM_HINTS"), 32, 0, motif_on, 5)
			libx11.XFlush(dpy)
			assert wait_until(lambda: get_prop_longs(dpy, win_right, "_NET_FRAME_EXTENTS") == [0, 0, 30, 0]), "dynamic _MOTIF_WM_HINTS re-enable frame failed"
			assert get_window_parent_and_rect(dpy, root, win_right)[0] != root, "dynamic SSD window not reparented into frame"

			send_client_message(dpy, root, win1, atom(dpy, "_NET_ACTIVE_WINDOW"), [2, 0, 0, 0, 0])
			time.sleep(0.15)
			_, rect_ocean = get_window_parent_and_rect(dpy, root, win1)
			ocean_img = libx11.XGetImage(dpy, root, rect_ocean[0] + 24, rect_ocean[1] + 10, 1, 1, 0xFFFFFFFF, 2)
			assert ocean_img, "failed to sample Ocean titlebar pixel"
			ocean_px = list(ctypes.string_at(XImage.from_address(ocean_img).data, 4))
			libx11.XDestroyImage(ocean_img)

			settings_path = os.path.join(tmp_home, ".config", "gellium", "settings.conf")
			with open(settings_path, "w", encoding="utf-8") as f:
				f.write("themeMode=dark\naccentId=4\n")
			os.kill(wm.pid, signal.SIGUSR2)
			subprocess.run([os.path.join(BUILD_DIR, "gellium-ctl"), "reload"], env=env, check=False)
			time.sleep(0.45)

			crimson_img = libx11.XGetImage(dpy, root, rect_ocean[0] + 24, rect_ocean[1] + 10, 1, 1, 0xFFFFFFFF, 2)
			assert crimson_img, "failed to sample Crimson titlebar pixel"
			crimson_px = list(ctypes.string_at(XImage.from_address(crimson_img).data, 4))
			libx11.XDestroyImage(crimson_img)
			assert crimson_px[2] > ocean_px[2] + 30 and ocean_px[0] > crimson_px[0] + 30, \
				f"titlebar did not follow accent color (Ocean BGR={ocean_px[:3]}, Crimson BGR={crimson_px[:3]})"

			if SCREENSHOT_DIR:
				capture_png(dpy, root, os.path.join(SCREENSHOT_DIR, "wm_crimson.png"))

			with open(settings_path, "w", encoding="utf-8") as f:
				f.write("themeMode=light\naccentId=2\n")
			os.kill(wm.pid, signal.SIGUSR2)
			subprocess.run([os.path.join(BUILD_DIR, "gellium-ctl"), "reload"], env=env, check=False)
			time.sleep(0.55)

			if SCREENSHOT_DIR:
				capture_png(dpy, root, os.path.join(SCREENSHOT_DIR, "wm_light.png"))

			rect_before = get_window_parent_and_rect(dpy, root, win1)[1]
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[1, atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ"), atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT"), 1, 0]
			)
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == (0, 92, 1000, 668)), \
				f"maximize before restart failed: {get_window_parent_and_rect(dpy, root, win1)[1]}"
			send_client_message(dpy, root, win_csd, atom(dpy, "WM_CHANGE_STATE"), [3, 0, 0, 0, 0])
			assert wait_until(lambda: hidden_atom in get_prop_longs(dpy, win_csd, "_NET_WM_STATE")), "minimize win_csd before restart failed"

			subprocess.run([os.path.join(BUILD_DIR, "gellium-ctl"), "restart"], env=env, check=True)
			time.sleep(0.55)
			assert wait_until(lambda: win1 in get_prop_longs(dpy, root, "_NET_CLIENT_LIST"), timeout=4.0), "win1 lost after full DE restart"
			assert wait_until(lambda: win_csd in get_prop_longs(dpy, root, "_NET_CLIENT_LIST"), timeout=4.0), "minimized CSD window lost after full DE restart"
			assert wait_until(lambda: win_right in get_prop_longs(dpy, root, "_NET_CLIENT_LIST"), timeout=4.0), "win_right lost after full DE restart"
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == (0, 92, 1000, 668)), \
				f"maximized win1 ignored panel workarea after restart: {get_window_parent_and_rect(dpy, root, win1)[1]}"
			maximized_atoms = get_prop_longs(dpy, win1, "_NET_WM_STATE")
			assert atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ") in maximized_atoms and atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT") in maximized_atoms, \
				"maximized state lost after restart"
			send_client_message(
				dpy, root, win1, atom(dpy, "_NET_WM_STATE"),
				[0, atom(dpy, "_NET_WM_STATE_MAXIMIZED_HORZ"), atom(dpy, "_NET_WM_STATE_MAXIMIZED_VERT"), 1, 0]
			)
			assert wait_until(lambda: get_window_parent_and_rect(dpy, root, win1)[1] == rect_before), \
				f"restore geometry lost after restart: got {get_window_parent_and_rect(dpy, root, win1)[1]} expected {rect_before}"
			assert hidden_atom in get_prop_longs(dpy, win_csd, "_NET_WM_STATE"), "minimized CSD state lost after restart"
			assert wait_until(lambda: len(get_prop_longs(dpy, root, "_NET_WORKAREA")) >= 4 and get_prop_longs(dpy, root, "_NET_WORKAREA")[1] >= 92), \
				f"top bar workarea lost after full DE restart"

			subprocess.run(["xrandr", "--display", testDisplay, "--delmonitor", "MonLeft"], check=True)
			subprocess.run(["xrandr", "--display", testDisplay, "--delmonitor", "MonRight"], check=True)
			subprocess.run(["xrandr", "--display", testDisplay, "--setmonitor", "MonLeft", "800/200x760/190+600+0", "default"], check=True)
			subprocess.run(["xrandr", "--display", testDisplay, "--setmonitor", "MonRight", "600/160x620/150+0+140", "none"], check=True)
			subprocess.run([os.path.join(BUILD_DIR, "gellium-ctl"), "reload"], env=env, check=False)
			time.sleep(0.35)
			assert wait_until(lambda: wm.poll() is None and win1 in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), "WM crashed after monitor rearrangement"

			libx11.XDestroyWindow(dpy, win_right)
			libx11.XDestroyWindow(dpy, win_csd)
			libx11.XDestroyWindow(dpy, win1)
			libx11.XFlush(dpy)
			assert wait_until(lambda: win1 not in get_prop_longs(dpy, root, "_NET_CLIENT_LIST")), "destroyed window still in _NET_CLIENT_LIST"

		print(f"wm_xephyr_integration ({SUITE}): all tests passed")
		return 0
	finally:
		if dpy:
			libx11.XCloseDisplay(dpy)
		for p in reversed(procs):
			if p.poll() is None:
				p.terminate()
		for p in reversed(procs):
			try:
				p.wait(timeout=2)
			except subprocess.TimeoutExpired:
				p.kill()
		shutil.rmtree(tmp_home, ignore_errors=True)


if __name__ == "__main__":
	sys.exit(main())
