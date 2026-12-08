#!/usr/bin/env python3
"""Stand-ins for grumpyscreen.cfg's [commands] while the simulator runs.

fake_moonraker.py writes these into the session's UI config instead of the device
scripts, so the settings panel's buttons act on the simulation and never on
the machine running it:

    restart-gui       the UI exits and sim.sh starts it again
    switch-to-stock   wait 10 seconds, then succeed without changing anything
    factory-reset     wait 10 seconds, then succeed without changing anything
    support-zip       wait 10 seconds, then succeed without creating an archive;
                      SIM_SUPPORT_ZIP_EXIT_CODE simulates a script failure
    restart-wifi      the fake wpa_supplicant drops and rejoins

    python3 tools/sim_hook.py <action> [--port 7125]
"""
import argparse
import os
import subprocess
import socket
import sys
import time


def wpa(request):
    d = os.environ.get("WPA_SUPPLICANT_SOCKET")
    if not d or not os.path.isdir(d):
        return
    me = "/tmp/sim_hook_%d" % os.getpid()
    s = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    s.bind(me)
    try:
        for name in os.listdir(d):
            s.sendto(request.encode(), os.path.join(d, name))
            s.settimeout(2)
            s.recv(256)
    finally:
        s.close()
        os.unlink(me)


def restart_gui(session):
    """sim.sh relaunches the UI when it finds this flag after the UI exits."""
    open(os.path.join(session, "restart-gui"), "w").close()
    # let the UI's call return first, as the device's init script does
    subprocess.Popen(["sh", "-c", "sleep 0.5; kill -TERM %d" % os.getppid()], start_new_session=True)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("action")
    ap.add_argument("--port", type=int, default=7125)
    a = ap.parse_args()
    session = "/tmp/grumpy-sim-%d" % a.port
    print("[sim_hook] %s" % a.action, flush=True)
    if a.action in ("switch-to-stock", "factory-reset", "support-zip"):
        print("[sim_hook] waiting 10 seconds to preview the executing dialog", flush=True)
        time.sleep(10)
        exit_code = int(os.environ.get("SIM_SUPPORT_ZIP_EXIT_CODE", "0")) if a.action == "support-zip" else 0
        print("[sim_hook] finished with exit code %d; no changes made" % exit_code, flush=True)
        return exit_code
    elif a.action == "restart-wifi":
        wpa("SIM_RESTART")
        time.sleep(1)
        return 0
    elif a.action == "restart-gui":
        restart_gui(session)
        return 0
    else:
        print("[sim_hook] unknown action %s" % a.action)
        return 1


if __name__ == "__main__":
    sys.exit(main())
