#!/usr/bin/env python3
import os
import shutil
import stat
import subprocess
import sys
import tempfile
import time

BUS_NAME = "org.freedesktop.impl.portal.desktop.gellium"
OBJECT_PATH = "/org/freedesktop/portal/desktop"
FILE_CHOOSER_IFACE = "org.freedesktop.impl.portal.FileChooser"


def call_open_file():
	return subprocess.run(
		[
			"gdbus",
			"call",
			"--session",
			"--dest",
			BUS_NAME,
			"--object-path",
			OBJECT_PATH,
			"--method",
			f"{FILE_CHOOSER_IFACE}.OpenFile",
			"/org/freedesktop/portal/desktop/request/test/1",
			"org.example.TestApp",
			"",
			"Open",
			"{}",
		],
		capture_output=True,
		text=True,
		check=True,
	).stdout


def wait_for_open_file():
	deadline = time.monotonic() + 5.0
	while time.monotonic() < deadline:
		try:
			return call_open_file()
		except subprocess.CalledProcessError:
			continue
	raise AssertionError("portal backend did not respond to FileChooser.OpenFile")


def run_inside_session():
	reply = wait_for_open_file()
	assert "(uint32 0," in reply, f"unexpected portal response: {reply}"
	assert "file:///tmp/sibling-picked.txt" in reply, f"sibling canopener was not used: {reply}"


def main():
	if len(sys.argv) != 2:
		sys.stderr.write("usage: testPortalFileChooser.py <gellium-portal-bin>\n")
		return 2

	if "--inside-session" in sys.argv:
		return 2

	portal_src = os.path.abspath(sys.argv[1])
	with tempfile.TemporaryDirectory() as tmpdir:
		bin_dir = os.path.join(tmpdir, "bin")
		os.makedirs(bin_dir, exist_ok=True)
		portal_copy = os.path.join(bin_dir, "gellium-portal")
		shutil.copy2(portal_src, portal_copy)

		sibling_canopener = os.path.join(bin_dir, "gellium-canopener")
		with open(sibling_canopener, "w", encoding="utf-8") as f:
			f.write("#!/bin/sh\nprintf 'file:///tmp/sibling-picked.txt\\n'\n")
		os.chmod(sibling_canopener, os.stat(sibling_canopener).st_mode | stat.S_IXUSR | stat.S_IXGRP | stat.S_IXOTH)

		service_dir = os.path.join(tmpdir, ".local", "share", "dbus-1", "services")
		os.makedirs(service_dir, exist_ok=True)
		service_path = os.path.join(service_dir, f"{BUS_NAME}.service")
		with open(service_path, "w", encoding="utf-8") as service_file:
			service_file.write(f"[D-BUS Service]\nName={BUS_NAME}\nExec=\"{portal_copy}\"\n")

		env = os.environ.copy()
		env["HOME"] = tmpdir
		env["XDG_DATA_HOME"] = os.path.join(tmpdir, ".local", "share")
		env.pop("GELLIUM_CANOPENER_BIN", None)
		env["XDG_RUNTIME_DIR"] = tmpdir

		result = subprocess.run(
			[
				"dbus-run-session",
				"--",
				sys.executable,
				os.path.abspath(__file__),
				"--run-session",
			],
			env=env,
			capture_output=True,
			text=True,
		)
		if result.returncode != 0:
			sys.stderr.write(result.stdout)
			sys.stderr.write(result.stderr)
			return result.returncode
	return 0


if __name__ == "__main__":
	if len(sys.argv) == 2 and sys.argv[1] == "--run-session":
		run_inside_session()
		sys.exit(0)
	sys.exit(main())
