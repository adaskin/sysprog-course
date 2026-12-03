"""bench_sandboxes.py: what does each kind of wall cost? Start `true` many times.

    python3 bench_sandboxes.py          # tries every option this machine has

`true` does nothing, so the time is pure overhead: fork/exec, namespaces,
container setup, ... (A microVM like Firecracker would add a whole kernel boot.)
"""
import shutil
import statistics
import subprocess
import sys
import time

OPTIONS = [
    ("plain fork+exec", ["true"], 50),
    ("through a shell", ["sh", "-c", "true"], 50),
    ("python3 start", [sys.executable, "-c", "pass"], 10),
    ("unshare -rn (namespaces)", ["unshare", "-rn", "true"], 50),
    ("bwrap (bubblewrap)", ["bwrap", "--ro-bind", "/", "/", "--unshare-all", "true"], 50),
    ("sandbox-exec (Seatbelt)", ["sandbox-exec", "-p", "(version 1)(allow default)", "true"], 50),
    ("docker run (container)", ["docker", "run", "--rm", "--network", "none", "alpine:3.20", "true"], 5),
]


def works(cmd):
    if not shutil.which(cmd[0]):
        return False
    return subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL).returncode == 0


print("%-28s %10s %10s" % ("how", "median ms", "runs"))
for name, cmd, runs in OPTIONS:
    if not works(cmd):
        print("%-28s %10s" % (name, "n/a"))
        continue
    times = []
    for _ in range(runs):
        t0 = time.perf_counter()
        subprocess.run(cmd, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        times.append((time.perf_counter() - t0) * 1000)
    print("%-28s %10.1f %10d" % (name, statistics.median(times), runs))
