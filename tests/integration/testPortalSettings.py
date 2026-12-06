#!/usr/bin/env python3
import os
import selectors
import shutil
import subprocess
import sys
import tempfile
import time

BUS_NAME = "org.freedesktop.impl.portal.desktop.gellium"
OBJECT_PATH = "/org/freedesktop/portal/desktop"
SETTINGS_IFACE = "org.freedesktop.impl.portal.Settings"
APPEARANCE_NS = "org.freedesktop.appearance"


def run_gdbus(method, *args):
	return subprocess.run(
		["gdbus", "call", "--session", "--dest", BUS_NAME, "--object-path", OBJECT_PATH, "--method", f"{SETTINGS_IFACE}.{method}", *args],
		capture_output=True,
		text=True,
		check=True,
	).stdout


def update_settings(config_path, theme_mode, accent_id):
	with open(config_path, "w", encoding="utf-8") as config_file:
		config_file.write(f"themeMode={theme_mode}\naccentId={accent_id}\n")


def wait_for_backend():
	deadline = time.monotonic() + 5.0
	while time.monotonic() < deadline:
		try:
			return run_gdbus("ReadOne", APPEARANCE_NS, "accent-color")
		except subprocess.CalledProcessError:
			continue
	raise AssertionError("portal backend did not acquire its D-Bus name")


def run_inside_session(backend_path):
	home = os.environ["HOME"]
	config_dir = os.path.join(home, ".config", "gellium")
	os.makedirs(config_dir, exist_ok=True)
	config_path = os.path.join(config_dir, "settings.conf")
	update_settings(config_path, "light", 5)

	service_dir = os.path.join(home, ".local", "share", "dbus-1", "services")
	os.makedirs(service_dir, exist_ok=True)
	service_path = os.path.join(service_dir, f"{BUS_NAME}.service")
	with open(service_path, "w", encoding="utf-8") as service_file:
		service_file.write(f"[D-BUS Service]\nName={BUS_NAME}\nExec=\"{backend_path}\"\n")

	monitor = None
	try:
		accent_reply = wait_for_backend()
		assert "0.12156862745098039" in accent_reply
		assert "0.56862745098039214" in accent_reply
		assert "0.41960784313725491" in accent_reply

		read_all = run_gdbus("ReadAll", f"['{APPEARANCE_NS}']")
		assert "'color-scheme': <uint32 2>" in read_all
		assert "'accent-color': <(" in read_all

		monitor = subprocess.Popen(
			["gdbus", "monitor", "--session", "--dest", BUS_NAME, "--object-path", OBJECT_PATH],
			stdout=subprocess.PIPE,
			stderr=subprocess.DEVNULL,
			bufsize=0,
		)
		assert monitor.stdout is not None
		selector = selectors.DefaultSelector()
		selector.register(monitor.stdout, selectors.EVENT_READ)
		registration = selector.select(timeout=3.0)
		assert registration, "D-Bus signal monitor did not start"
		os.read(monitor.stdout.fileno(), 4096)

		update_settings(config_path, "dark", 6)
		seen = set()
		deadline = time.monotonic() + 5.0
		while time.monotonic() < deadline and seen != {"accent-color", "color-scheme"}:
			for ready, _ in selector.select(timeout=max(0.0, deadline - time.monotonic())):
				output = os.read(ready.fileobj.fileno(), 4096).decode("utf-8", errors="replace")
				for key in ("accent-color", "color-scheme"):
					if key in output:
						seen.add(key)
		selector.close()
		color_scheme_reply = run_gdbus("ReadOne", APPEARANCE_NS, "color-scheme")
		assert seen == {"accent-color", "color-scheme"}, f"missing setting-change signals: {seen}; current color scheme={color_scheme_reply}"
		return 0
	finally:
		if monitor is not None:
			monitor.terminate()
			monitor.wait(timeout=2.0)


def main():
	if len(sys.argv) == 3 and sys.argv[1] == "--inside-session":
		return run_inside_session(sys.argv[2])
	if len(sys.argv) != 2:
		return 2
	if shutil.which("dbus-run-session") is None or shutil.which("gdbus") is None:
		print("SKIP: dbus-run-session or gdbus is unavailable")
		return 0

	backend_path = os.path.abspath(sys.argv[1])
	with tempfile.TemporaryDirectory(prefix="gellium-portal-test-") as home:
		env = os.environ.copy()
		env["HOME"] = home
		env["XDG_DATA_HOME"] = os.path.join(home, ".local", "share")
		return subprocess.run(
			["dbus-run-session", "--", sys.executable, os.path.abspath(__file__), "--inside-session", backend_path],
			env=env,
			check=False,
		).returncode


if __name__ == "__main__":
	sys.exit(main())
