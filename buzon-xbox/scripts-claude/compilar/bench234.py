"""Buzon 234: one xemu bench run of the wt-164-pbxa test build (XBOX_AUTOPILOT).

  python -I bench234.py <run name> <pushKB> <kickoffKB> <pak file> [timeout s]

Writes D:\\bench.txt and assets.pak into the ISO tree, repacks the ISO, starts
xemu (only the one it opens is ever closed), listens on UDP 9997 until the
game logs "bench done", and saves the log as netlog-234-<run>.txt next to this
script. Holds BUILD.lock for the whole run (waits for it first).
"""
import os
import shutil
import socket
import subprocess
import sys
import time

ROOT = r"C:\Users\xeodeo\Desktop\Minecraft en xboox clasico"
WT = os.path.join(ROOT, "wt-164-pbxa")
BIN = os.path.join(WT, "bin", "xbox-autotest")
ISO_DIR = os.path.join(BIN, "iso")
ISO = os.path.join(BIN, "OptiCraft.iso")
XISO = os.path.join(ROOT, "xbox-tools", "artifacts", "extract-xiso.exe")
XEMU = r"C:\RetroXeo\emulators\xemu\xemu.exe"
LOCK = os.path.join(ROOT, "buzon-xbox", "BUILD.lock")
HERE = os.path.dirname(os.path.abspath(__file__))
PORT = 9997


def main():
    run, push, kick, pak = sys.argv[1:5]
    timeout = int(sys.argv[5]) if len(sys.argv) > 5 else 600
    while os.path.exists(LOCK):
        time.sleep(20)
    with open(LOCK, "w") as f:
        f.write(f"pushbuf-xadpcm-234 (Opus 5.5) xemu bench {run} {time.strftime('%H:%M')}\n")
    proc = None
    try:
        with open(os.path.join(ISO_DIR, "bench.txt"), "w") as f:
            f.write(f"bench234{run} {push} {kick}\n")
        if os.path.abspath(pak) != os.path.abspath(os.path.join(ISO_DIR, "assets.pak")):
            shutil.copyfile(pak, os.path.join(ISO_DIR, "assets.pak"))
        if os.path.exists(ISO):
            os.remove(ISO)
        subprocess.run([XISO, "-c", ISO_DIR, ISO], check=True, stdout=subprocess.DEVNULL)
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.bind(("0.0.0.0", PORT))
        sock.settimeout(1.0)
        out_path = os.path.join(HERE, f"netlog-234-{run}.txt")
        proc = subprocess.Popen([XEMU, "-dvd_path", ISO])
        print(f"xemu pid {proc.pid}, log {out_path}", flush=True)
        start = time.time()
        with open(out_path, "w", encoding="utf-8") as out:
            while time.time() - start < timeout:
                try:
                    data, _ = sock.recvfrom(4096)
                except socket.timeout:
                    if proc.poll() is not None:
                        print("xemu exited", flush=True)
                        break
                    continue
                line = data.decode("latin-1", "replace")
                out.write(line)
                out.flush()
                if "[bench]" in line or "push buffer" in line or "bench " in line:
                    sys.stdout.write(line)
                    sys.stdout.flush()
                if "[bench] done" in line:
                    break
        sock.close()
    finally:
        if proc is not None and proc.poll() is None:
            proc.kill()   # our own xemu only
            proc.wait(10)
        if os.path.exists(LOCK):
            os.remove(LOCK)


if __name__ == "__main__":
    main()
